using System.Net;
using System.Text;

namespace ChannelsDvr.Client.Tests;

/// <summary>
/// Sends a fixture file for each known path, and 404 for all other paths. It also records each request.
/// </summary>
internal sealed class FixtureHandler : HttpMessageHandler
{
    private readonly Dictionary<string, string> _routes = new(StringComparer.Ordinal)
    {
        ["/status"] = "status.json",
        ["/dvr"] = "dvr.json",
        ["/api/v1/channels"] = "channels.json",
        ["/api/v1/shows"] = "shows.json",
        ["/api/v1/shows/30713987"] = "show.json",
        ["/api/v1/episodes"] = "episodes.json",
        ["/devices/ANY/guide"] = "guide.json",
        ["/devices/ANY/guide/now"] = "guide-now.json",
        ["/dvr/jobs"] = "jobs.json",
        ["/dvr/events/subscribe"] = "events.json",
    };

    public List<Uri> Requests { get; } = [];

    protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken cancellationToken)
    {
        var uri = request.RequestUri!;
        Requests.Add(uri);

        if (!_routes.TryGetValue(uri.AbsolutePath, out var file))
        {
            return Task.FromResult(new HttpResponseMessage(HttpStatusCode.NotFound)
            {
                Content = new StringContent("404 not found", Encoding.UTF8, "text/plain"),
            });
        }

        var json = File.ReadAllText(Path.Combine(AppContext.BaseDirectory, "Fixtures", file));
        return Task.FromResult(new HttpResponseMessage(HttpStatusCode.OK)
        {
            Content = new StringContent(json, Encoding.UTF8, "application/json"),
        });
    }
}
