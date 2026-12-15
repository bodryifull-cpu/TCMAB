using System.IO.Pipes;
using System.Text;
using System.Text.Json;
using CopySAB.Settings.Models;
using CopySAB.Settings.Services;
using Xunit;

namespace CopySAB.Settings.Tests;

public class PipeProtocolTests : IDisposable
{
    private readonly string _pipeName;
    private readonly NamedPipeServerStream _server;
    private readonly PipeClient _client;

    public PipeProtocolTests()
    {
        _pipeName = $"CopySAB_test_{Guid.NewGuid():N}";
        _server = new NamedPipeServerStream(_pipeName, PipeDirection.InOut, 1, PipeTransmissionMode.Byte, PipeOptions.Asynchronous);
        _client = new PipeClient(_pipeName);
    }

    public void Dispose()
    {
        _client.Dispose();
        _server.Dispose();
    }

    [Fact]
    public async Task GetConfig_Returns_Config_When_Server_Responds()
    {
        var expectedConfig = new Config
        {
            Explorer = new ExplorerConfig { Enabled = true },
        };

        var serverTask = RunServerAsync(async request =>
        {
            Assert.Equal("GetConfig", request.Type);
            var response = new ProtocolResponse
            {
                Id = request.Id,
                Type = "GetConfigResponse",
                Success = true,
                Payload = new { config = expectedConfig },
            };
            await WriteResponseAsync(response);
        });

        var config = await _client.GetConfigAsync();

        Assert.NotNull(config);
        Assert.Equal(expectedConfig.Explorer.Enabled, config.Explorer.Enabled);

        await serverTask;
    }

    [Fact]
    public async Task SetConfig_Returns_True_When_Server_Accepts()
    {
        var config = new Config
        {
            Explorer = new ExplorerConfig { Enabled = false },
        };

        var serverTask = RunServerAsync(async request =>
        {
            Assert.Equal("SetConfig", request.Type);
            var response = new ProtocolResponse
            {
                Id = request.Id,
                Type = "SetConfigResponse",
                Success = true,
                Payload = new { appliedModules = new[] { "explorer" }, rejectedKeys = Array.Empty<string>() },
            };
            await WriteResponseAsync(response);
        });

        var result = await _client.SetConfigAsync(config);

        Assert.True(result);
        await serverTask;
    }

    [Fact]
    public async Task GetStatus_Parses_Extra_Fields()
    {
        var serverTask = RunServerAsync(async request =>
        {
            Assert.Equal("GetStatus", request.Type);
            var response = new ProtocolResponse
            {
                Id = request.Id,
                Type = "GetStatusResponse",
                Success = true,
                Payload = new
                {
                    coreVersion = "0.3.0",
                    windowsBuild = "22631.9999",
                    uptimeSeconds = 120,
                    watchdogRestarts = 5,
                    modules = new Dictionary<string, ModuleStatus>(),
                    extraUnknownField = "ignored",
                },
            };
            await WriteResponseAsync(response);
        });

        var status = await _client.GetStatusAsync();

        Assert.NotNull(status);
        Assert.Equal("0.3.0", status.CoreVersion);
        Assert.Equal(120, status.UptimeSeconds);
        Assert.Equal(5, status.WatchdogRestarts);

        await serverTask;
    }

    [Fact]
    public async Task ModuleToggle_Works()
    {
        var serverTask = RunServerAsync(async request =>
        {
            Assert.Equal("ModuleToggle", request.Type);
            var response = new ProtocolResponse
            {
                Id = request.Id,
                Type = "ModuleToggleResponse",
                Success = true,
                Payload = new { module = "explorer", enabled = false, state = "disabled" },
            };
            await WriteResponseAsync(response);
        });

        var result = await _client.ModuleToggleAsync("explorer", false);

        Assert.True(result);
        await serverTask;
    }

    [Fact]
    public async Task RestartExplorer_Works()
    {
        var serverTask = RunServerAsync(async request =>
        {
            Assert.Equal("RestartExplorer", request.Type);
            var response = new ProtocolResponse
            {
                Id = request.Id,
                Type = "RestartExplorerResponse",
                Success = true,
                Payload = new { restarted = true },
            };
            await WriteResponseAsync(response);
        });

        var result = await _client.RestartExplorerAsync();

        Assert.True(result);
        await serverTask;
    }

    private async Task RunServerAsync(Func<ProtocolRequest, Task> handleRequest)
    {
        await _server.WaitForConnectionAsync();

        var lengthBytes = new byte[4];
        var read = await _server.ReadAsync(lengthBytes.AsMemory(0, 4));
        Assert.Equal(4, read);

        var length = BitConverter.ToInt32(lengthBytes, 0);
        var requestBytes = new byte[length];
        var totalRead = 0;
        while (totalRead < length)
        {
            var chunk = await _server.ReadAsync(requestBytes.AsMemory(totalRead, length - totalRead));
            Assert.True(chunk > 0);
            totalRead += chunk;
        }

        var requestJson = Encoding.UTF8.GetString(requestBytes);
        var request = JsonSerializer.Deserialize<ProtocolRequest>(requestJson, PipeClient.ProtocolOptions);
        Assert.NotNull(request);

        await handleRequest(request);
    }

    private async Task WriteResponseAsync(ProtocolResponse response)
    {
        var json = JsonSerializer.Serialize(response, PipeClient.ProtocolOptions);
        var bytes = Encoding.UTF8.GetBytes(json);
        var lengthBytes = BitConverter.GetBytes(bytes.Length);

        await _server.WriteAsync(lengthBytes);
        await _server.WriteAsync(bytes);
        await _server.FlushAsync();
    }
}
