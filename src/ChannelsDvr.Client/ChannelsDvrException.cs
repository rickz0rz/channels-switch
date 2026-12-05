using System.Net;

namespace ChannelsDvr.Client;

/// <summary>
/// The server sent a status code that is not a success code.
/// </summary>
public sealed class ChannelsDvrException(HttpStatusCode statusCode, string path, string? body)
    : Exception($"Channels DVR returned {(int)statusCode} ({statusCode}) for {path}.")
{
    public HttpStatusCode StatusCode { get; } = statusCode;
    public string Path { get; } = path;

    /// <summary>
    /// The start of the response body, for diagnostics. The server sends "404 not found" as text, for example.
    /// </summary>
    public string? Body { get; } = body;
}
