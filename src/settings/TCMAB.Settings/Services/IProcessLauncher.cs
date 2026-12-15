namespace TCMAB.Settings.Services;

public interface IProcessLauncher
{
    Task<bool> StartHiddenAsync(string fileName, string arguments);
}
