namespace ChannelsDvr.Client.Models;

/// <summary>
/// The status of the server, from <c>GET /status</c>.
/// </summary>
public sealed class ServerStatus
{
    public string Name { get; set; } = "";
    public string Version { get; set; } = "";
    public string Os { get; set; } = "";
    public string Arch { get; set; } = "";
    public bool Booted { get; set; }
    public int LocalPort { get; set; }
    public string Subscription { get; set; } = "";
    public DateTimeOffset? StartTime { get; set; }

    /// <summary>
    /// The features of the server, for example <c>dvr</c>, <c>guide</c> and <c>transcode</c>.
    /// </summary>
    public IReadOnlyDictionary<string, bool> Features { get; set; } = new Dictionary<string, bool>();
}

/// <summary>
/// The status of the DVR, from <c>GET /dvr</c>.
/// </summary>
public sealed class DvrStatus
{
    public bool Enabled { get; set; }

    /// <summary>
    /// The DVR state, for example <c>running</c>.
    /// </summary>
    public string Status { get; set; } = "";

    public bool Busy { get; set; }

    /// <summary>
    /// The number of clients that are connected.
    /// </summary>
    public int Clients { get; set; }

    /// <summary>
    /// The current activities. The key is the activity name and the value is a text that a person can read.
    /// </summary>
    public IReadOnlyDictionary<string, string> Activity { get; set; } = new Dictionary<string, string>();

    public DiskUsage? Disk { get; set; }
    public GuideSummary? Guide { get; set; }
    public LibraryStats? Stats { get; set; }
    public bool HasLiveTvSources { get; set; }
}

public sealed class DiskUsage
{
    public long Free { get; set; }
    public long Total { get; set; }
    public long Used { get; set; }
}

public sealed class GuideSummary
{
    public int NumLineups { get; set; }
    public int NumShows { get; set; }
    public int NumAirings { get; set; }

    /// <summary>
    /// The time of the last guide update, in Unix seconds.
    /// </summary>
    public long UpdatedAt { get; set; }

    public DateTimeOffset UpdatedAtTime => DateTimeOffset.FromUnixTimeSeconds(UpdatedAt);
}

public sealed class LibraryStats
{
    public int Groups { get; set; }
    public int Files { get; set; }
    public int Jobs { get; set; }
    public int Rules { get; set; }
}
