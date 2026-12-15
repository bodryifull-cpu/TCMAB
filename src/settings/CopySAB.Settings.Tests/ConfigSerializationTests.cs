using System.Text.Json;
using CopySAB.Settings.Models;
using CopySAB.Settings.Services;
using Xunit;

namespace CopySAB.Settings.Tests;

public class ConfigSerializationTests
{
    [Fact]
    public void Config_RoundTrip_Preserves_Explorer()
    {
        var config = new Config
        {
            Explorer = new ExplorerConfig { Enabled = false },
        };

        var json = PipeClient.ConfigToJson(config);
        Assert.Contains("\"explorer\"", json);
        Assert.Contains("\"enabled\":false", json);

        var roundTrip = PipeClient.JsonToConfig(json);
        Assert.NotNull(roundTrip);
        Assert.Equal(config.Explorer.Enabled, roundTrip.Explorer.Enabled);
    }

    [Fact]
    public void Config_Defaults_Are_Reasonable()
    {
        var config = new Config();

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
