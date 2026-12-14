using System.Text.Json.Serialization;

namespace CopySAB.Settings.Models;

public sealed class Config
{
    [JsonPropertyName("taskbar")]
    public TaskbarConfig Taskbar { get; set; } = new();

    [JsonPropertyName("start_menu")]
    public StartMenuConfig StartMenu { get; set; } = new();

    [JsonPropertyName("explorer")]
    public ExplorerConfig Explorer { get; set; } = new();
}

public sealed class TaskbarConfig
{
    [JsonPropertyName("enabled")]
    public bool Enabled { get; set; } = true;

    [JsonPropertyName("combine_buttons")]
    public bool CombineButtons { get; set; }

    [JsonPropertyName("show_labels")]
    public bool ShowLabels { get; set; } = true;

    [JsonPropertyName("taskbar_position")]
    public int TaskbarPosition { get; set; }

    [JsonPropertyName("small_buttons")]
    public bool SmallButtons { get; set; }

    [JsonPropertyName("classic_tray")]
    public bool ClassicTray { get; set; }
}

public sealed class StartMenuConfig
{
    [JsonPropertyName("enabled")]
    public bool Enabled { get; set; } = true;
}

public sealed class ExplorerConfig
{
    [JsonPropertyName("enabled")]
    public bool Enabled { get; set; } = true;
}
