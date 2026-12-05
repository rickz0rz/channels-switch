using System.Text.Json;

namespace ChannelsDvr.Client.Models;

/// <summary>
/// One event from <c>GET /dvr/events/subscribe</c>.
/// </summary>
/// <remarks>
/// Seen types: <c>hello</c>, <c>activities.set</c> and <c>upnext.updated</c>.
/// The server can send other types. Ignore the types that you do not know.
/// </remarks>
public sealed class DvrEvent
{
    public string Type { get; set; } = "";
    public string? Name { get; set; }
    public string? Version { get; set; }

    /// <summary>
    /// The event value. Its JSON type changes with <see cref="Type"/>.
    /// </summary>
    public JsonElement? Value { get; set; }

    /// <summary>
    /// The value as a string, or null when the value is not a JSON string.
    /// </summary>
    public string? StringValue => Value is { ValueKind: JsonValueKind.String } v ? v.GetString() : null;
}
