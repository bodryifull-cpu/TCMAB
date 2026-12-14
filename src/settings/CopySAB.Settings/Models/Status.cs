using System.Text.Json.Serialization;

namespace CopySAB.Settings.Models;

public sealed class Status
{
    [JsonPropertyName("coreVersion")]
    public string? CoreVersion { get; set; }

    [JsonPropertyName("windowsBuild")]
    public string? WindowsBuild { get; set; }

    [JsonPropertyName("uptimeSeconds")]
    public int UptimeSeconds { get; set; }

    [JsonPropertyName("watchdogRestarts")]
    public int WatchdogRestarts { get; set; }

    [JsonPropertyName("modules")]
    public Dictionary<string, ModuleStatus>? Modules { get; set; }
}

public sealed class ModuleStatus
{
    [JsonPropertyName("enabled")]
    public bool Enabled { get; set; }

    [JsonPropertyName("state")]
    public string? State { get; set; }

    [JsonPropertyName("lastError")]
    public string? LastError { get; set; }
}
