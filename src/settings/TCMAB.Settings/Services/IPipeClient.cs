using TCMAB.Settings.Models;

namespace TCMAB.Settings.Services;

public interface IPipeClient
{
    ConnectionState State { get; }
    string? LastError { get; }

    Task<Config?> GetConfigAsync(CancellationToken cancellationToken = default);
    Task<bool> SetConfigAsync(Config config, CancellationToken cancellationToken = default);
    Task<Status?> GetStatusAsync(CancellationToken cancellationToken = default);
    Task<bool> RestartExplorerAsync(bool force = false, CancellationToken cancellationToken = default);
    Task<bool> ModuleToggleAsync(string module, bool enabled, CancellationToken cancellationToken = default);
}
