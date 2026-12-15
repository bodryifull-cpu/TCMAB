using System.Diagnostics;

namespace TCMAB.Settings.Services;

public sealed class ProcessLauncher : IProcessLauncher
{
    public Task<bool> StartHiddenAsync(string fileName, string arguments)
    {
        var startInfo = new ProcessStartInfo(fileName, arguments)
        {
            CreateNoWindow = true,
            UseShellExecute = false,
        };

        using var process = Process.Start(startInfo);
        return Task.FromResult(process is not null);
    }
}
