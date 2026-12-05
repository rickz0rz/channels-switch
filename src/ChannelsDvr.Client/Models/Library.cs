using System.Text.Json.Serialization;

namespace ChannelsDvr.Client.Models;

// The models in this file come from the /api/v1 endpoints. These endpoints use snake_case names.
// The *_at values are Unix milliseconds.

/// <summary>
/// A channel from <c>GET /api/v1/channels</c>.
/// </summary>
public sealed class Channel
{
    /// <summary>
    /// The channel identifier. It is usually the same as <see cref="Number"/>.
    /// </summary>
    public string Id { get; set; } = "";

    /// <summary>
    /// The guide number, for example <c>4.1</c>. Use this value to make a live stream URI.
    /// </summary>
    public string Number { get; set; } = "";

    public string Name { get; set; } = "";
    public string? LogoUrl { get; set; }
    public string? SourceName { get; set; }
    public string? SourceId { get; set; }
    public string? StationId { get; set; }

    [JsonPropertyName("hd")]
    public bool IsHd { get; set; }

    [JsonPropertyName("hidden")]
    public bool IsHidden { get; set; }
}

/// <summary>
/// A recorded TV show from <c>GET /api/v1/shows</c>.
/// </summary>
public sealed class Show
{
    public string Id { get; set; } = "";
    public string Name { get; set; } = "";
    public string? Summary { get; set; }
    public string? ImageUrl { get; set; }
    public int? ReleaseYear { get; set; }
    public string? ReleaseDate { get; set; }
    public IReadOnlyList<string> Genres { get; set; } = [];
    public IReadOnlyList<string> Categories { get; set; } = [];
    public IReadOnlyList<string> Cast { get; set; } = [];
    public int EpisodeCount { get; set; }
    public int NumberUnwatched { get; set; }
    public bool Favorited { get; set; }
    public long? LastWatchedAt { get; set; }
    public long? LastRecordedAt { get; set; }
    public long CreatedAt { get; set; }
    public long UpdatedAt { get; set; }

    public DateTimeOffset? LastRecordedAtTime => FromUnixMs(LastRecordedAt);

    internal static DateTimeOffset? FromUnixMs(long? value) =>
        value is > 0 ? DateTimeOffset.FromUnixTimeMilliseconds(value.Value) : null;
}

/// <summary>
/// A recorded episode from <c>GET /api/v1/episodes</c>.
/// The <see cref="Id"/> is also the DVR file identifier for playback.
/// </summary>
public sealed class Episode
{
    public string Id { get; set; } = "";
    public string ShowId { get; set; } = "";
    public string? ProgramId { get; set; }

    /// <summary>
    /// The channel number of the recording.
    /// </summary>
    public string? Channel { get; set; }

    public string Title { get; set; } = "";
    public string? EpisodeTitle { get; set; }
    public string? EventTitle { get; set; }
    public int? SeasonNumber { get; set; }
    public int? EpisodeNumber { get; set; }
    public string? Summary { get; set; }
    public string? FullSummary { get; set; }
    public string? ContentRating { get; set; }
    public string? ImageUrl { get; set; }

    /// <summary>
    /// A preview frame of the recording, as an absolute URI on the server.
    /// </summary>
    public string? ThumbnailUrl { get; set; }

    /// <summary>
    /// The length of the recording, in seconds.
    /// </summary>
    public double Duration { get; set; }

    /// <summary>
    /// The resume position, in seconds.
    /// </summary>
    public double PlaybackTime { get; set; }

    public string? OriginalAirDate { get; set; }
    public IReadOnlyList<string> Genres { get; set; } = [];
    public IReadOnlyList<string> Tags { get; set; } = [];
    public IReadOnlyList<string> Categories { get; set; } = [];
    public IReadOnlyList<string> Cast { get; set; } = [];
    public IReadOnlyList<string> Directors { get; set; } = [];

    /// <summary>
    /// The commercial breaks, as a flat list of start and end pairs in seconds:
    /// <c>[start1, end1, start2, end2, ...]</c>. Use <see cref="CommercialBreaks"/> to read them as pairs.
    /// </summary>
    public IReadOnlyList<double> Commercials { get; set; } = [];

    public bool Watched { get; set; }
    public bool Favorited { get; set; }
    public bool Delayed { get; set; }
    public bool Cancelled { get; set; }
    public bool Corrupted { get; set; }

    /// <summary>
    /// True when the recording is complete. False while the recording continues.
    /// </summary>
    public bool Completed { get; set; }

    /// <summary>
    /// True when commercial detection is complete.
    /// </summary>
    public bool Processed { get; set; }

    public bool Locked { get; set; }
    public bool Verified { get; set; }
    public long? LastWatchedAt { get; set; }
    public long CreatedAt { get; set; }
    public long UpdatedAt { get; set; }

    public TimeSpan Length => TimeSpan.FromSeconds(Duration);
    public TimeSpan ResumePosition => TimeSpan.FromSeconds(PlaybackTime);
    public DateTimeOffset? CreatedAtTime => Show.FromUnixMs(CreatedAt);

    /// <summary>
    /// The commercial breaks as start and end pairs. An odd last value has no pair and is ignored.
    /// </summary>
    public IEnumerable<(TimeSpan Start, TimeSpan End)> CommercialBreaks
    {
        get
        {
            for (var i = 0; i + 1 < Commercials.Count; i += 2)
            {
                yield return (TimeSpan.FromSeconds(Commercials[i]), TimeSpan.FromSeconds(Commercials[i + 1]));
            }
        }
    }
}
