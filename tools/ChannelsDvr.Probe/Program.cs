// Probe: reads a Channels DVR server with ChannelsDvr.Client and prints a summary.
// Usage: ChannelsDvr.Probe <server-uri> [--events <seconds>]
// Example: ChannelsDvr.Probe http://192.0.2.10:8089 --events 10

using System.Diagnostics;
using System.Globalization;
using ChannelsDvr.Client;

if (args.Length < 1 || !Uri.TryCreate(args[0], UriKind.Absolute, out var server))
{
    Console.Error.WriteLine("Usage: ChannelsDvr.Probe <server-uri> [--events <seconds>]");
    return 2;
}

var eventSeconds = 0;
var eventsIndex = Array.IndexOf(args, "--events");
if (eventsIndex >= 0 && eventsIndex + 1 < args.Length)
{
    eventSeconds = int.Parse(args[eventsIndex + 1], CultureInfo.InvariantCulture);
}

using var client = new ChannelsDvrClient(server);

var status = await Timed("status", () => client.GetServerStatusAsync());
Console.WriteLine($"  {status.Name} {status.Version} ({status.Os}/{status.Arch}), subscription: {status.Subscription}");

var dvr = await Timed("dvr", () => client.GetDvrStatusAsync());
Console.WriteLine($"  {dvr.Status}, {dvr.Stats?.Files} files, {dvr.Stats?.Jobs} jobs, {dvr.Clients} clients");
foreach (var (name, text) in dvr.Activity)
{
    Console.WriteLine($"  activity {name}: {text}");
}

var channels = await Timed("channels", () => client.GetChannelsAsync());
Console.WriteLine($"  {channels.Count} channels, {channels.Count(c => !c.IsHidden)} visible");

var now = await Timed("guide/now", () => client.GetGuideNowAsync());
foreach (var entry in now.Where(g => !g.Channel.IsHidden).Take(5))
{
    var airing = entry.Airings.FirstOrDefault(a => a.IsOnAt(DateTimeOffset.Now));
    Console.WriteLine($"  {entry.Channel.Number,-6} {entry.Channel.Name,-12} {airing?.Title} {airing?.EpisodeTitle}");
}

var guide = await Timed("guide (3 h)", () => client.GetGuideAsync(DateTimeOffset.Now, TimeSpan.FromHours(3)));
Console.WriteLine($"  {guide.Count} channels, {guide.Sum(g => g.Airings.Count)} airings");

var shows = await Timed("shows", () => client.GetShowsAsync());
Console.WriteLine($"  {shows.Count} shows");

var episodes = await Timed("episodes", () => client.GetEpisodesAsync());
Console.WriteLine($"  {episodes.Count} episodes");
var latest = episodes.OrderByDescending(e => e.CreatedAt).FirstOrDefault();
if (latest is not null)
{
    Console.WriteLine($"  newest: {latest.Title} S{latest.SeasonNumber}E{latest.EpisodeNumber} \"{latest.EpisodeTitle}\"");
    Console.WriteLine($"  length {latest.Length:hh\\:mm\\:ss}, {latest.CommercialBreaks.Count()} commercial breaks");
    Console.WriteLine($"  ts:  {client.GetRecordingStreamUri(latest.Id)}");
    Console.WriteLine($"  hls: {client.GetRecordingStreamUri(latest.Id, StreamFormat.Hls)}");
}

var jobs = await Timed("jobs", () => client.GetRecordingJobsAsync());
foreach (var job in jobs.OrderBy(j => j.Time).Take(5))
{
    Console.WriteLine($"  {job.StartsAt.ToLocalTime():ddd HH:mm} {job.Name}");
}

if (channels.FirstOrDefault(c => !c.IsHidden) is { } first)
{
    Console.WriteLine($"live: {client.GetChannelStreamUri(first.Number)}");
}

if (eventSeconds > 0)
{
    Console.WriteLine($"events ({eventSeconds} s):");
    using var cts = new CancellationTokenSource(TimeSpan.FromSeconds(eventSeconds));
    try
    {
        await foreach (var dvrEvent in client.SubscribeEventsAsync(cts.Token))
        {
            Console.WriteLine($"  {dvrEvent.Type} {dvrEvent.Name} {dvrEvent.StringValue ?? dvrEvent.Version}");
        }
    }
    catch (OperationCanceledException) when (cts.IsCancellationRequested)
    {
        // The time is up. This is the usual end of the event read.
    }
}

return 0;

static async Task<T> Timed<T>(string name, Func<Task<T>> call)
{
    var watch = Stopwatch.StartNew();
    var result = await call();
    Console.WriteLine($"{name} ({watch.ElapsedMilliseconds} ms)");
    return result;
}
