using System.Text.Json.Serialization;
using ChannelsDvr.Client.Models;

namespace ChannelsDvr.Client.Serialization;

// The serializers come from source generation, because Native AOT cannot use reflection-based JSON.
// The model properties use "set" and not "init". For init properties, the generated code sets each
// property in one object initializer. Then a key that is not in the JSON replaces the default value
// (for example "= []") with null.

/// <summary>
/// JSON metadata for the endpoints that use snake_case names (/status, /dvr and /api/v1).
/// </summary>
[JsonSourceGenerationOptions(
    PropertyNamingPolicy = JsonKnownNamingPolicy.SnakeCaseLower,
    Converters = [typeof(NullAsEmptyStringListConverter), typeof(NullAsEmptyDoubleListConverter)])]
[JsonSerializable(typeof(ServerStatus))]
[JsonSerializable(typeof(DvrStatus))]
[JsonSerializable(typeof(List<Channel>))]
[JsonSerializable(typeof(List<Show>))]
[JsonSerializable(typeof(Show))]
[JsonSerializable(typeof(List<Episode>))]
[JsonSerializable(typeof(Episode))]
internal sealed partial class SnakeCaseJsonContext : JsonSerializerContext;

/// <summary>
/// JSON metadata for the endpoints that use PascalCase names (/devices and /dvr/*).
/// The server writes "ID" and "ChannelID", so the names are not case-sensitive.
/// </summary>
[JsonSourceGenerationOptions(
    PropertyNameCaseInsensitive = true,
    Converters = [typeof(NullAsEmptyStringListConverter), typeof(NullAsEmptyDoubleListConverter)])]
[JsonSerializable(typeof(List<GuideChannel>))]
[JsonSerializable(typeof(List<RecordingJob>))]
[JsonSerializable(typeof(DvrEvent))]
internal sealed partial class PascalCaseJsonContext : JsonSerializerContext;
