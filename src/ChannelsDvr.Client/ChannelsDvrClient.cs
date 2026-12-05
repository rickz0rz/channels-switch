using System.Globalization;
using System.Net;
using System.Net.Http.Json;
using System.Runtime.CompilerServices;
using System.Text.Json;
using System.Text.Json.Serialization.Metadata;
using ChannelsDvr.Client.Models;
using ChannelsDvr.Client.Serialization;

namespace ChannelsDvr.Client;

/// <summary>
/// A client for the HTTP API of a Channels DVR server. The default port of the server is 8089.
/// </summary>
/// <remarks>
/// Channels DVR does not publish this API. The endpoints come from a live server (version 2026.10).
/// Refer to docs/channels-dvr-api.md for the endpoint list.
/// </remarks>
public sealed class ChannelsDvrClient : IDisposable
{
    /// <summary>
    /// The device name that tells the server to select a tuner.
    /// </summary>
    public const string AnyDevice = "ANY";

    private const int MaxErrorBodyLength = 512;

    private readonly HttpClient _http;
    private readonly bool _ownsHttpClient;

    /// <summary>
    /// Makes a client with its own <see cref="HttpClient"/>. The client asks for gzip responses,
    /// because they are approximately 7 times smaller. The full guide for one hour is 2.1 MB as JSON
    /// and 0.3 MB with gzip.
    /// </summary>
    public ChannelsDvrClient(Uri baseAddress)
        : this(CreateHttpClient(baseAddress), ownsHttpClient: true)
    {
    }

    /// <summary>
    /// Makes a client with an <see cref="HttpClient"/> that you supply.
    /// The <see cref="HttpClient.BaseAddress"/> must be the server root, for example <c>http://192.0.2.10:8089/</c>.
    /// </summary>
    public ChannelsDvrClient(HttpClient httpClient, bool ownsHttpClient = false)
    {
        ArgumentNullException.ThrowIfNull(httpClient);
        if (httpClient.BaseAddress is null)
        {
            throw new ArgumentException("The HttpClient must have a BaseAddress.", nameof(httpClient));
        }

        _http = httpClient;
        _ownsHttpClient = ownsHttpClient;
    }

    public Uri BaseAddress => _http.BaseAddress!;

    public static HttpClient CreateHttpClient(Uri baseAddress)
    {
        ArgumentNullException.ThrowIfNull(baseAddress);

        var handler = new SocketsHttpHandler
        {
            AutomaticDecompression = DecompressionMethods.GZip | DecompressionMethods.Deflate,
            ConnectTimeout = TimeSpan.FromSeconds(10),
        };

        return new HttpClient(handler)
        {
            BaseAddress = EnsureTrailingSlash(baseAddress),
            Timeout = TimeSpan.FromSeconds(60),
        };
    }

    // Server

    public Task<ServerStatus> GetServerStatusAsync(CancellationToken cancellationToken = default) =>
        GetAsync("status", SnakeCaseJsonContext.Default.ServerStatus, cancellationToken);

    public Task<DvrStatus> GetDvrStatusAsync(CancellationToken cancellationToken = default) =>
        GetAsync("dvr", SnakeCaseJsonContext.Default.DvrStatus, cancellationToken);

    // Live TV

    /// <summary>
    /// Gets all channels of all sources. The list includes hidden channels. Use <see cref="Channel.IsHidden"/> to remove them.
    /// </summary>
    public async Task<IReadOnlyList<Channel>> GetChannelsAsync(CancellationToken cancellationToken = default) =>
        await GetAsync("api/v1/channels", SnakeCaseJsonContext.Default.ListChannel, cancellationToken).ConfigureAwait(false);

    /// <summary>
    /// Gets the guide for all channels, for the airings that overlap the time window.
    /// </summary>
    /// <remarks>
    /// The server cannot filter by channel, so the response is large: approximately 2,000 airings for 3 hours
    /// on 550 channels. Ask for small windows (1 to 3 hours) and get more when the user scrolls.
    /// </remarks>
    public async Task<IReadOnlyList<GuideChannel>> GetGuideAsync(
        DateTimeOffset start,
        TimeSpan duration,
        CancellationToken cancellationToken = default)
    {
        if (duration <= TimeSpan.Zero)
        {
            throw new ArgumentOutOfRangeException(nameof(duration), "The duration must be more than zero.");
        }

        var path = string.Create(
            CultureInfo.InvariantCulture,
            $"devices/{AnyDevice}/guide?time={start.ToUnixTimeSeconds()}&duration={(long)duration.TotalSeconds}");
        return await GetAsync(path, PascalCaseJsonContext.Default.ListGuideChannel, cancellationToken).ConfigureAwait(false);
    }

    /// <summary>
    /// Gets the airing that is on now for each channel.
    /// </summary>
    public async Task<IReadOnlyList<GuideChannel>> GetGuideNowAsync(CancellationToken cancellationToken = default) =>
        await GetAsync($"devices/{AnyDevice}/guide/now", PascalCaseJsonContext.Default.ListGuideChannel, cancellationToken)
            .ConfigureAwait(false);

    // Library

    public async Task<IReadOnlyList<Show>> GetShowsAsync(CancellationToken cancellationToken = default) =>
        await GetAsync("api/v1/shows", SnakeCaseJsonContext.Default.ListShow, cancellationToken).ConfigureAwait(false);

    public Task<Show> GetShowAsync(string showId, CancellationToken cancellationToken = default) =>
        GetAsync($"api/v1/shows/{Escape(showId)}", SnakeCaseJsonContext.Default.Show, cancellationToken);

    /// <summary>
    /// Gets the recorded episodes of a show. The server sorts them from the newest to the oldest.
    /// </summary>
    public async Task<IReadOnlyList<Episode>> GetShowEpisodesAsync(string showId, CancellationToken cancellationToken = default) =>
        await GetAsync($"api/v1/shows/{Escape(showId)}/episodes", SnakeCaseJsonContext.Default.ListEpisode, cancellationToken)
            .ConfigureAwait(false);

    /// <summary>
    /// Gets all recorded episodes of all shows.
    /// </summary>
    public async Task<IReadOnlyList<Episode>> GetEpisodesAsync(CancellationToken cancellationToken = default) =>
        await GetAsync("api/v1/episodes", SnakeCaseJsonContext.Default.ListEpisode, cancellationToken).ConfigureAwait(false);

    public Task<Episode> GetEpisodeAsync(string episodeId, CancellationToken cancellationToken = default) =>
        GetAsync($"api/v1/episodes/{Escape(episodeId)}", SnakeCaseJsonContext.Default.Episode, cancellationToken);

    // DVR

    /// <summary>
    /// Gets the scheduled recordings.
    /// </summary>
    public async Task<IReadOnlyList<RecordingJob>> GetRecordingJobsAsync(CancellationToken cancellationToken = default) =>
        await GetAsync("dvr/jobs", PascalCaseJsonContext.Default.ListRecordingJob, cancellationToken).ConfigureAwait(false);

    /// <summary>
    /// Reads the event stream of the server until you cancel it or the server closes the connection.
    /// </summary>
    /// <remarks>
    /// The first event has the type <c>hello</c>. The server then sends the current activities, and
    /// after that it sends each change.
    /// </remarks>
    public async IAsyncEnumerable<DvrEvent> SubscribeEventsAsync(
        [EnumeratorCancellation] CancellationToken cancellationToken = default)
    {
        const string path = "dvr/events/subscribe";

        // ResponseHeadersRead: HttpClient.Timeout stops at the headers, so the body can stay open.
        using var response = await _http
            .GetAsync(path, HttpCompletionOption.ResponseHeadersRead, cancellationToken)
            .ConfigureAwait(false);
        await EnsureSuccessAsync(response, path, cancellationToken).ConfigureAwait(false);

        var stream = await response.Content.ReadAsStreamAsync(cancellationToken).ConfigureAwait(false);
        await using (stream.ConfigureAwait(false))
        {
            // The server sends one JSON object after the other, with no array around them.
            var events = JsonSerializer.DeserializeAsyncEnumerable(
                stream,
                PascalCaseJsonContext.Default.DvrEvent,
                topLevelValues: true,
                cancellationToken);

            await foreach (var dvrEvent in events.ConfigureAwait(false))
            {
                if (dvrEvent is not null)
                {
                    yield return dvrEvent;
                }
            }
        }
    }

    // Stream URIs. These methods send no request. Give the URI to the player.

    /// <summary>
    /// Gets the URI of a live channel.
    /// </summary>
    /// <remarks>
    /// The server tunes a tuner when the player opens this URI.
    /// Over-the-air and cable channels are often MPEG-2 video and AC-3 audio. 1080i is frequent.
    /// </remarks>
    public Uri GetChannelStreamUri(string channelNumber, StreamFormat format = StreamFormat.MpegTs, string device = AnyDevice)
    {
        var suffix = format == StreamFormat.Hls ? "hls/master.m3u8" : "stream.mpg";
        return new Uri(BaseAddress, $"devices/{Escape(device)}/channels/{Escape(channelNumber)}/{suffix}");
    }

    /// <summary>
    /// Gets the URI of a recording. The file identifier is the same as <see cref="Episode.Id"/>.
    /// </summary>
    /// <remarks>
    /// Open the HLS playlist only when you play it. The server shows a "Watching" activity for the
    /// recording when a client reads the playlist.
    /// </remarks>
    public Uri GetRecordingStreamUri(string fileId, StreamFormat format = StreamFormat.MpegTs)
    {
        var suffix = format == StreamFormat.Hls ? "hls/master.m3u8" : "stream.mpg";
        return new Uri(BaseAddress, $"dvr/files/{Escape(fileId)}/{suffix}");
    }

    public void Dispose()
    {
        if (_ownsHttpClient)
        {
            _http.Dispose();
        }
    }

    private async Task<T> GetAsync<T>(string path, JsonTypeInfo<T> typeInfo, CancellationToken cancellationToken)
    {
        // ResponseHeadersRead: the JSON reader reads from the network stream, and does not buffer
        // the full body first. This uses less memory for the large guide responses.
        using var response = await _http
            .GetAsync(path, HttpCompletionOption.ResponseHeadersRead, cancellationToken)
            .ConfigureAwait(false);
        await EnsureSuccessAsync(response, path, cancellationToken).ConfigureAwait(false);

        var value = await response.Content.ReadFromJsonAsync(typeInfo, cancellationToken).ConfigureAwait(false);
        return value ?? throw new JsonException($"Channels DVR returned null for {path}.");
    }

    private static async Task EnsureSuccessAsync(HttpResponseMessage response, string path, CancellationToken cancellationToken)
    {
        if (response.IsSuccessStatusCode)
        {
            return;
        }

        string? body = null;
        try
        {
            body = await response.Content.ReadAsStringAsync(cancellationToken).ConfigureAwait(false);
            if (body.Length > MaxErrorBodyLength)
            {
                body = body[..MaxErrorBodyLength];
            }
        }
        catch (HttpRequestException)
        {
            // The body is only for diagnostics. Report the status code without it.
        }

        throw new ChannelsDvrException(response.StatusCode, path, body);
    }

    private static string Escape(string value)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(value);
        return Uri.EscapeDataString(value);
    }

    private static Uri EnsureTrailingSlash(Uri uri) =>
        uri.AbsoluteUri.EndsWith('/') ? uri : new Uri(uri.AbsoluteUri + "/");
}
