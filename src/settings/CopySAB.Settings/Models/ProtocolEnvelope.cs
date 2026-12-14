using System.Text.Json.Serialization;

namespace CopySAB.Settings.Models;

public sealed class ProtocolRequest
{
    [JsonPropertyName("id")]
    public string Id { get; set; } = string.Empty;

    [JsonPropertyName("type")]
    public string Type { get; set; } = string.Empty;

    [JsonPropertyName("payload")]
    public object Payload { get; set; } = new object();
}

public sealed class ProtocolResponse
{
    [JsonPropertyName("id")]
    public string Id { get; set; } = string.Empty;

    [JsonPropertyName("type")]
    public string Type { get; set; } = string.Empty;

    [JsonPropertyName("success")]
    public bool Success { get; set; }

    [JsonPropertyName("error")]
    public ProtocolError? Error { get; set; }

    [JsonPropertyName("payload")]
    public object? Payload { get; set; }
}

public sealed class ProtocolError
{
    [JsonPropertyName("code")]
    public string Code { get; set; } = string.Empty;

    [JsonPropertyName("message")]
    public string? Message { get; set; }

    [JsonPropertyName("module")]
    public string? Module { get; set; }
}
