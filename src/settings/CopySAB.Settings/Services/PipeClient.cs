using System.IO.Pipes;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;
using CopySAB.Settings.Models;

namespace CopySAB.Settings.Services;

public sealed class PipeClient : IPipeClient, IDisposable
{
    private const int ConnectTimeoutMs = 3000;
    private const int MaxMessageSize = 64 * 1024;

    public static JsonSerializerOptions ProtocolOptions { get; } = new(JsonSerializerDefaults.Web)
    {
        WriteIndented = false,
    };

    public static JsonSerializerOptions ConfigOptions { get; } = new()
    {
        PropertyNamingPolicy = JsonNamingPolicy.SnakeCaseLower,
        WriteIndented = false,
    };

    private readonly SemaphoreSlim _lock = new(1, 1);
    private readonly string _pipeName;
    private NamedPipeClientStream? _stream;

    public ConnectionState State { get; private set; } = ConnectionState.Unknown;
    public string? LastError { get; private set; }

    public PipeClient(string pipeName = "CopySAB_v1")
    {
        _pipeName = pipeName;
    }

    public static string ConfigToJson(Config config) => JsonSerializer.Serialize(config, ConfigOptions);

    public static Config JsonToConfig(string json) => JsonSerializer.Deserialize<Config>(json, ConfigOptions) ?? new Config();

    public async Task<Config?> GetConfigAsync(CancellationToken cancellationToken = default)
    {
        var response = await SendRequestAsync("GetConfig", new { }, cancellationToken).ConfigureAwait(false);
        if (response?.Success != true || response.Payload is null)
            return null;

        var json = JsonSerializer.Serialize(response.Payload, ConfigOptions);
        var wrapper = JsonSerializer.Deserialize<GetConfigResponsePayload>(json, ConfigOptions);
        return wrapper?.Config;
    }

    public async Task<bool> SetConfigAsync(Config config, CancellationToken cancellationToken = default)
    {
        var response = await SendRequestAsync("SetConfig", new { config }, cancellationToken).ConfigureAwait(false);
        return response?.Success == true;
    }

    public async Task<Status?> GetStatusAsync(CancellationToken cancellationToken = default)
    {
        var response = await SendRequestAsync("GetStatus", new { }, cancellationToken).ConfigureAwait(false);
        if (response?.Success != true || response.Payload is null)
            return null;

        var json = JsonSerializer.Serialize(response.Payload, ProtocolOptions);
        return JsonSerializer.Deserialize<Status>(json, ProtocolOptions);
    }

    public async Task<bool> RestartExplorerAsync(bool force = false, CancellationToken cancellationToken = default)
    {
        var response = await SendRequestAsync("RestartExplorer", new { force }, cancellationToken).ConfigureAwait(false);
        return response?.Success == true;
    }

    public async Task<bool> ModuleToggleAsync(string module, bool enabled, CancellationToken cancellationToken = default)
    {
        var response = await SendRequestAsync("ModuleToggle", new { module, enabled }, cancellationToken).ConfigureAwait(false);
        return response?.Success == true;
    }

    private async Task<ProtocolResponse?> SendRequestAsync(string type, object payload, CancellationToken cancellationToken)
    {
        await _lock.WaitAsync(cancellationToken).ConfigureAwait(false);
        try
        {
            var stream = await GetStreamAsync(cancellationToken).ConfigureAwait(false);
            if (stream is null)
            {
                State = ConnectionState.Disconnected;
                return null;
            }

            var request = new ProtocolRequest
            {
                Id = Guid.NewGuid().ToString(),
                Type = type,
                Payload = payload
            };

            var requestJson = JsonSerializer.Serialize(request, ProtocolOptions);
            var requestBytes = Encoding.UTF8.GetBytes(requestJson);

            if (requestBytes.Length > MaxMessageSize)
            {
                LastError = "REQUEST_TOO_LARGE";
                State = ConnectionState.Error;
                return null;
            }

            var lengthBytes = BitConverter.GetBytes(requestBytes.Length);
            await stream.WriteAsync(lengthBytes, cancellationToken).ConfigureAwait(false);
            await stream.WriteAsync(requestBytes, cancellationToken).ConfigureAwait(false);
            await stream.FlushAsync(cancellationToken).ConfigureAwait(false);

            var responseLengthBytes = new byte[4];
            var read = await stream.ReadAsync(responseLengthBytes.AsMemory(0, 4), cancellationToken).ConfigureAwait(false);
            if (read < 4)
            {
                LastError = "TIMEOUT";
                State = ConnectionState.Error;
                await ResetStreamAsync().ConfigureAwait(false);
                return null;
            }

            var responseLength = BitConverter.ToInt32(responseLengthBytes, 0);
            if (responseLength < 0 || responseLength > MaxMessageSize)
            {
                LastError = "INVALID_RESPONSE_SIZE";
                State = ConnectionState.Error;
                await ResetStreamAsync().ConfigureAwait(false);
                return null;
            }

            var responseBytes = new byte[responseLength];
            var totalRead = 0;
            while (totalRead < responseLength)
            {
                var chunk = await stream.ReadAsync(responseBytes.AsMemory(totalRead, responseLength - totalRead), cancellationToken).ConfigureAwait(false);
                if (chunk == 0)
                {
                    LastError = "TIMEOUT";
                    State = ConnectionState.Error;
                    await ResetStreamAsync().ConfigureAwait(false);
                    return null;
                }
                totalRead += chunk;
            }

            var responseJson = Encoding.UTF8.GetString(responseBytes);
            var response = JsonSerializer.Deserialize<ProtocolResponse>(responseJson, ProtocolOptions);

            State = response?.Success == true ? ConnectionState.Connected : ConnectionState.Error;
            if (response?.Success == false)
            {
                LastError = response.Error?.Code ?? "UNKNOWN_ERROR";
            }

            return response;
        }
        catch (OperationCanceledException)
        {
            State = ConnectionState.Error;
            LastError = "TIMEOUT";
            throw;
        }
        catch (TimeoutException)
        {
            State = ConnectionState.Error;
            LastError = "TIMEOUT";
            await ResetStreamAsync().ConfigureAwait(false);
            return null;
        }
        catch (Exception ex)
        {
            State = ConnectionState.Error;
            LastError = ex.Message;
            await ResetStreamAsync().ConfigureAwait(false);
            return null;
        }
        finally
        {
            _lock.Release();
        }
    }

    private async Task<NamedPipeClientStream?> GetStreamAsync(CancellationToken cancellationToken)
    {
        if (_stream is { IsConnected: true })
            return _stream;

        _stream?.Dispose();
        _stream = new NamedPipeClientStream(".", _pipeName, PipeDirection.InOut, PipeOptions.Asynchronous);

        try
        {
            await _stream.ConnectAsync(ConnectTimeoutMs, cancellationToken).ConfigureAwait(false);
            State = ConnectionState.Connected;
            LastError = null;
            return _stream;
        }
        catch (Exception)
        {
            _stream.Dispose();
            _stream = null;
            State = ConnectionState.Disconnected;
            LastError = "PIPE_NOT_FOUND";
            return null;
        }
    }

    private async Task ResetStreamAsync()
    {
        if (_stream is not null)
        {
            try
            {
                await _stream.DisposeAsync().ConfigureAwait(false);
            }
            catch
            {
                // ignore cleanup errors
            }
            _stream = null;
        }
    }

    public void Dispose()
    {
        _stream?.Dispose();
        _lock.Dispose();
    }

    private sealed class GetConfigResponsePayload
    {
        [JsonPropertyName("config")]
        public Config? Config { get; set; }
    }
}
