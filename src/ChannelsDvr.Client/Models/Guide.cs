using System.Text.Json.Serialization;

namespace ChannelsDvr.Client.Models;

// The models in this file come from the /devices and /dvr endpoints. These endpoints use PascalCase names.
// The Time values are Unix seconds.

/// <summary>
/// One channel of the guide and its airings, from <c>GET /devices/ANY/guide</c>.
/// </summary>
public sealed class GuideChannel
{
    public GuideChannelInfo Channel { get; set; } = new();
    public IReadOnlyList<Airing> Airings { get; set; } = [];
}

public sealed class GuideChannelInfo
{
    /// <summary>
    /// The guide number, for example <c>4.1</c>. Use this value to make a live stream URI.
    /// </summary>
    public string Number { get; set; } = "";

    public string Name { get; set; } = "";
    public string? CallSign { get; set; }
    public string? Title { get; set; }
    public string? Description { get; set; }
    public string? Image { get; set; }
    public string? ChannelId { get; set; }
    public string? DeviceId { get; set; }
    public string? Station { get; set; }

    [JsonPropertyName("HD")]
    public bool IsHd { get; set; }

    [JsonPropertyName("Hidden")]
    public bool IsHidden { get; set; }

    public IReadOnlyList<string> Categories { get; set; } = [];
    public IReadOnlyList<string> Genres { get; set; } = [];
    public IReadOnlyList<string> Tags { get; set; } = [];
}

/// <summary>
/// One airing of a program on a channel.
/// </summary>
public sealed class Airing
{
    /// <summary>
    /// The source of the guide data, for example <c>tms</c> or <c>placeholder</c>.
    /// </summary>
    public string? Source { get; set; }

    /// <summary>
    /// The channel number of the airing.
    /// </summary>
    public string Channel { get; set; } = "";

    /// <summary>
    /// The start time, in Unix seconds.
    /// </summary>
    public long Time { get; set; }

    /// <summary>
    /// The length, in seconds.
    /// </summary>
    public int Duration { get; set; }

    public string Title { get; set; } = "";
    public string? EpisodeTitle { get; set; }
    public string? EventTitle { get; set; }
    public string? Summary { get; set; }
    public string? FullSummary { get; set; }
    public string? Image { get; set; }
    public string? OriginalDate { get; set; }
    public string? SeriesId { get; set; }
    public string? ProgramId { get; set; }
    public string? MovieId { get; set; }
    public int? SeasonNumber { get; set; }
    public int? EpisodeNumber { get; set; }
    public int? ReleaseYear { get; set; }
    public string? ContentRating { get; set; }
    public double? QualityRating { get; set; }
    public IReadOnlyList<string> Categories { get; set; } = [];
    public IReadOnlyList<string> Genres { get; set; } = [];
    public IReadOnlyList<string> Tags { get; set; } = [];
    public IReadOnlyList<string> Cast { get; set; } = [];
    public IReadOnlyList<string> Directors { get; set; } = [];
    public IReadOnlyList<string> TeamIds { get; set; } = [];

    public DateTimeOffset StartsAt => DateTimeOffset.FromUnixTimeSeconds(Time);
    public DateTimeOffset EndsAt => StartsAt.AddSeconds(Duration);

    public bool IsOnAt(DateTimeOffset moment) => moment >= StartsAt && moment < EndsAt;
}

/// <summary>
/// A scheduled recording, from <c>GET /dvr/jobs</c>.
/// </summary>
public sealed class RecordingJob
{
    public string Id { get; set; } = "";
    public string Name { get; set; } = "";

    /// <summary>
    /// The start time with padding, in Unix seconds.
    /// </summary>
    public long Time { get; set; }

    /// <summary>
    /// The length with padding, in seconds.
    /// </summary>
    public int Duration { get; set; }

    /// <summary>
    /// The channels that can record this airing, in order of preference.
    /// </summary>
    public IReadOnlyList<string> Channels { get; set; } = [];

    /// <summary>
    /// The channel that records. It is empty until the recording starts.
    /// </summary>
    public string? Channel { get; set; }

    public string? RuleId { get; set; }

    /// <summary>
    /// The DVR file of the recording. It is empty until the recording starts.
    /// </summary>
    public string? FileId { get; set; }

    public bool Skipped { get; set; }
    public bool Failed { get; set; }
    public bool Dead { get; set; }
    public string? Error { get; set; }
    public Airing? Airing { get; set; }

    public DateTimeOffset StartsAt => DateTimeOffset.FromUnixTimeSeconds(Time);
    public DateTimeOffset EndsAt => StartsAt.AddSeconds(Duration);
}
