using System.Net;

namespace ChannelsDvr.Client.Tests;

public sealed class ChannelsDvrClientTests : IDisposable
{
    private readonly FixtureHandler _handler = new();
    private readonly ChannelsDvrClient _client;

    public ChannelsDvrClientTests()
    {
        var http = new HttpClient(_handler) { BaseAddress = new Uri("http://dvr.test:8089/") };
        _client = new ChannelsDvrClient(http, ownsHttpClient: true);
    }

    public void Dispose() => _client.Dispose();

    [Fact]
    public async Task ServerStatus_ReadsSnakeCaseFields()
    {
        var status = await _client.GetServerStatusAsync();

        Assert.Equal("channels-dvr", status.Name);
        Assert.Equal(8089, status.LocalPort);
        Assert.True(status.Features["dvr"]);
        Assert.NotNull(status.StartTime);
    }

    [Fact]
    public async Task DvrStatus_ReadsNestedObjectsAndActivity()
    {
        var dvr = await _client.GetDvrStatusAsync();

        Assert.Equal("running", dvr.Status);
        Assert.Equal(98, dvr.Stats!.Files);
        Assert.True(dvr.Disk!.Total > 0);
        Assert.Equal(3, dvr.Guide!.NumLineups);
        Assert.Contains("Watching", Assert.Single(dvr.Activity).Value);
    }

    [Fact]
    public async Task Channels_ReadsFlagsWithCustomNames()
    {
        var channels = await _client.GetChannelsAsync();

        Assert.Equal("31.3", channels[0].Number);
        Assert.Equal("Grit", channels[0].Name);
        Assert.NotNull(channels[0].LogoUrl);
        Assert.Contains(channels, c => c.IsHidden);
        Assert.Contains(channels, c => c.IsHd);
    }

    [Fact]
    public async Task Episodes_ReadsTimesListsAndCommercials()
    {
        var episode = (await _client.GetEpisodesAsync())[0];

        Assert.Equal("395", episode.Id);
        Assert.Equal("30713987", episode.ShowId);
        Assert.Equal(2, episode.SeasonNumber);
        Assert.Equal(9, episode.EpisodeNumber);
        Assert.Equal(3601.574455, episode.Duration, precision: 6);
        Assert.Contains("HD", episode.Tags);
        Assert.Equal(12, episode.Commercials.Count);
        Assert.True(episode.Completed);
        Assert.Equal(2026, episode.CreatedAtTime!.Value.Year);
    }

    [Fact]
    public async Task Episode_CommercialBreaksArePairs()
    {
        var episode = (await _client.GetEpisodesAsync())[0];

        var breaks = episode.CommercialBreaks.ToList();

        Assert.Equal(6, breaks.Count);
        Assert.Equal(TimeSpan.FromSeconds(579.934), breaks[0].Start);
        Assert.Equal(TimeSpan.FromSeconds(740.784), breaks[0].End);
        Assert.All(breaks, b => Assert.True(b.End > b.Start));
    }

    [Fact]
    public async Task Show_ById()
    {
        var show = await _client.GetShowAsync("30713987");

        Assert.Equal("99 to Beat", show.Name);
        Assert.Equal(8, show.EpisodeCount);
        Assert.Contains("Ken Jeong", show.Cast);
    }

    [Fact]
    public async Task Guide_SendsUnixSecondsAndReadsPascalCase()
    {
        var start = DateTimeOffset.FromUnixTimeSeconds(1796437292);

        var guide = await _client.GetGuideAsync(start, TimeSpan.FromHours(3));

        Assert.Equal("?time=1796437292&duration=10800", _handler.Requests.Single().Query);

        var west = guide.Single(g => g.Channel.Number == "2.4");
        Assert.Equal("WEST", west.Channel.Name);
        Assert.False(west.Channel.IsHidden);

        var airing = west.Airings[0];
        Assert.Equal("The Wild, Wild West", airing.Title);
        Assert.Equal("183910", airing.SeriesId);
        Assert.StartsWith("EP", airing.ProgramId);
        Assert.Equal(airing.StartsAt.AddSeconds(airing.Duration), airing.EndsAt);

        // The "ID" fields (TeamIDs, MovieID) are uppercase on the server.
        Assert.Contains(guide.SelectMany(g => g.Airings), a => a.TeamIds.Count > 0);
        Assert.Contains(guide.SelectMany(g => g.Airings), a => a.QualityRating > 0 && a.MovieId is not null);
    }

    [Fact]
    public async Task Guide_NullListsBecomeEmptyLists()
    {
        // guide-now.json has "TeamIDs": null, "Directors": null, "Cast": null and "Tags": null.
        var airings = (await _client.GetGuideNowAsync()).SelectMany(g => g.Airings).ToList();

        Assert.All(airings, a =>
        {
            Assert.NotNull(a.TeamIds);
            Assert.NotNull(a.Directors);
            Assert.NotNull(a.Cast);
        });
    }

    [Fact]
    public async Task Guide_RejectsAnEmptyWindow()
    {
        await Assert.ThrowsAsync<ArgumentOutOfRangeException>(
            () => _client.GetGuideAsync(DateTimeOffset.UtcNow, TimeSpan.Zero));
    }

    [Fact]
    public async Task Jobs_ReadsUppercaseIdAndAiring()
    {
        var job = Assert.Single(await _client.GetRecordingJobsAsync());

        Assert.Equal("1796525940-5", job.Id);
        Assert.Equal("5", job.RuleId);
        Assert.Equal("Saturday Night Live", job.Airing!.Title);
        Assert.Contains("4.1", job.Channels);
    }

    [Fact]
    public async Task Events_ReadsConcatenatedObjects()
    {
        var events = new List<Models.DvrEvent>();
        await foreach (var dvrEvent in _client.SubscribeEventsAsync())
        {
            events.Add(dvrEvent);
        }

        Assert.Equal(2, events.Count);
        Assert.Equal("hello", events[0].Type);
        Assert.Equal("2026.10.24.0621", events[0].Version);
        Assert.Equal("activities.set", events[1].Type);
        Assert.StartsWith("Watching", events[1].StringValue);
    }

    [Fact]
    public async Task NotFound_ThrowsWithStatusAndBody()
    {
        var error = await Assert.ThrowsAsync<ChannelsDvrException>(() => _client.GetEpisodeAsync("does-not-exist"));

        Assert.Equal(HttpStatusCode.NotFound, error.StatusCode);
        Assert.Equal("api/v1/episodes/does-not-exist", error.Path);
        Assert.Equal("404 not found", error.Body);
    }

    [Theory]
    [InlineData(StreamFormat.MpegTs, "http://dvr.test:8089/devices/ANY/channels/4.1/stream.mpg")]
    [InlineData(StreamFormat.Hls, "http://dvr.test:8089/devices/ANY/channels/4.1/hls/master.m3u8")]
    public void ChannelStreamUri(StreamFormat format, string expected)
    {
        Assert.Equal(expected, _client.GetChannelStreamUri("4.1", format).AbsoluteUri);
        Assert.Empty(_handler.Requests);
    }

    [Theory]
    [InlineData(StreamFormat.MpegTs, "http://dvr.test:8089/dvr/files/395/stream.mpg")]
    [InlineData(StreamFormat.Hls, "http://dvr.test:8089/dvr/files/395/hls/master.m3u8")]
    public void RecordingStreamUri(StreamFormat format, string expected)
    {
        Assert.Equal(expected, _client.GetRecordingStreamUri("395", format).AbsoluteUri);
    }

    [Fact]
    public void StreamUri_EscapesIdentifiers()
    {
        Assert.Equal(
            "http://dvr.test:8089/dvr/files/a%2Fb/stream.mpg",
            _client.GetRecordingStreamUri("a/b").AbsoluteUri);
    }

    [Fact]
    public void CreateHttpClient_AddsTrailingSlash()
    {
        using var http = ChannelsDvrClient.CreateHttpClient(new Uri("http://dvr.test:8089/prefix"));

        Assert.Equal("http://dvr.test:8089/prefix/", http.BaseAddress!.AbsoluteUri);
    }
}
