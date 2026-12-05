using System.Text.Json;
using System.Text.Json.Serialization;

namespace ChannelsDvr.Client.Serialization;

// The server sends null for some empty lists, for example "TeamIDs": null.
// These converters read null as an empty list, so a list property in a model is never null.
// HandleNull is true, because without it the serializer does not call the converter for null.

internal abstract class NullAsEmptyListConverter<T> : JsonConverter<IReadOnlyList<T>>
{
    public override bool HandleNull => true;

    public override IReadOnlyList<T> Read(ref Utf8JsonReader reader, Type typeToConvert, JsonSerializerOptions options)
    {
        if (reader.TokenType == JsonTokenType.Null)
        {
            return [];
        }

        if (reader.TokenType != JsonTokenType.StartArray)
        {
            throw new JsonException($"Expected an array or null, got {reader.TokenType}.");
        }

        var items = new List<T>();
        while (reader.Read() && reader.TokenType != JsonTokenType.EndArray)
        {
            items.Add(ReadItem(ref reader));
        }

        return items;
    }

    public override void Write(Utf8JsonWriter writer, IReadOnlyList<T> value, JsonSerializerOptions options)
    {
        writer.WriteStartArray();
        foreach (var item in value)
        {
            WriteItem(writer, item);
        }

        writer.WriteEndArray();
    }

    protected abstract T ReadItem(ref Utf8JsonReader reader);

    protected abstract void WriteItem(Utf8JsonWriter writer, T item);
}

internal sealed class NullAsEmptyStringListConverter : NullAsEmptyListConverter<string>
{
    protected override string ReadItem(ref Utf8JsonReader reader) => reader.GetString() ?? "";

    protected override void WriteItem(Utf8JsonWriter writer, string item) => writer.WriteStringValue(item);
}

internal sealed class NullAsEmptyDoubleListConverter : NullAsEmptyListConverter<double>
{
    protected override double ReadItem(ref Utf8JsonReader reader) => reader.GetDouble();

    protected override void WriteItem(Utf8JsonWriter writer, double item) => writer.WriteNumberValue(item);
}
