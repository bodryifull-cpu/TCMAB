using System.Text.Json.Serialization;

namespace TCMAB.Settings.Models;

public sealed class Config
{
    [JsonPropertyName("explorer")]
    public ExplorerConfig Explorer { get; set; } = new();
}

public sealed class ExplorerConfig
{
    [JsonPropertyName("enabled")]
    public bool Enabled { get; set; } = true;
}
