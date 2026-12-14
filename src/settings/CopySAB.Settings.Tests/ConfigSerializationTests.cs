using System.Text.Json;
using CopySAB.Settings.Models;
using CopySAB.Settings.Services;
using Xunit;

namespace CopySAB.Settings.Tests;

public class ConfigSerializationTests
{
    [Fact]
    public void Config_RoundTrip_Preserves_SnakeCase()
    {
        var config = new Config
        {
            Taskbar = new TaskbarConfig
            {
                Enabled = true,
                CombineButtons = false,
                ShowLabels = true,
                TaskbarPosition = 2,
                SmallButtons = true,
                ClassicTray = false,
            },
            StartMenu = new StartMenuConfig { Enabled = true },
            Explorer = new ExplorerConfig { Enabled = false },
        };

        var json = PipeClient.ConfigToJson(config);
        Assert.Contains("\"combine_buttons\":false", json);
        Assert.Contains("\"show_labels\":true", json);
        Assert.Contains("\"taskbar_position\":2", json);
        Assert.Contains("\"small_buttons\":true", json);
        Assert.Contains("\"classic_tray\":false", json);
        Assert.Contains("\"start_menu\"", json);
        Assert.Contains("\"enabled\":false", json);

        var roundTrip = PipeClient.JsonToConfig(json);
        Assert.NotNull(roundTrip);
        Assert.Equal(config.Taskbar.CombineButtons, roundTrip.Taskbar.CombineButtons);
        Assert.Equal(config.Taskbar.ShowLabels, roundTrip.Taskbar.ShowLabels);
        Assert.Equal(config.Taskbar.TaskbarPosition, roundTrip.Taskbar.TaskbarPosition);
        Assert.Equal(config.Taskbar.SmallButtons, roundTrip.Taskbar.SmallButtons);
        Assert.Equal(config.Taskbar.ClassicTray, roundTrip.Taskbar.ClassicTray);
        Assert.Equal(config.StartMenu.Enabled, roundTrip.StartMenu.Enabled);
        Assert.Equal(config.Explorer.Enabled, roundTrip.Explorer.Enabled);
    }

    [Fact]
    public void Config_Defaults_Are_Reasonable()
    {
        var config = new Config();

        Assert.True(config.Taskbar.Enabled);
        Assert.False(config.Taskbar.CombineButtons);
        Assert.True(config.Taskbar.ShowLabels);
        Assert.Equal(0, config.Taskbar.TaskbarPosition);
        Assert.False(config.Taskbar.SmallButtons);
        Assert.False(config.Taskbar.ClassicTray);
        Assert.True(config.StartMenu.Enabled);
        Assert.True(config.Explorer.Enabled);
    }

    [Fact]
    public void Status_Deserialization_Ignores_Unknown_Fields()
    {
        const string json = """
            {
                "coreVersion": "0.2.0",
                "windowsBuild": "22631.1234",
                "uptimeSeconds": 42,
                "watchdogRestarts": 3,
                "modules": {},
                "unknownField": "should be ignored",
                "anotherUnknown": 123
            }
            """;

        var status = JsonSerializer.Deserialize<Status>(json, PipeClient.ProtocolOptions);

        Assert.NotNull(status);
        Assert.Equal("0.2.0", status.CoreVersion);
        Assert.Equal(42, status.UptimeSeconds);
        Assert.Equal(3, status.WatchdogRestarts);
    }
}
