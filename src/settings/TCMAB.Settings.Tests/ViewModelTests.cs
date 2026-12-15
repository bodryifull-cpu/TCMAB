using TCMAB.Settings.Models;
using TCMAB.Settings.Services;
using TCMAB.Settings.ViewModels;
using Xunit;

namespace TCMAB.Settings.Tests;

public class ViewModelTests
{
    private const string DummyLoaderPath = @"C:\nonexistent\tcmab-loader.exe";

    [Fact]
    public async Task PollAsync_Pulls_Config_When_Core_Available()
    {
        var client = new FakePipeClient
        {
            IsCoreAvailable = true,
            ConfigToReturn = new Config
            {
                Explorer = new ExplorerConfig { Enabled = false },
            },
        };
        var launcher = new FakeLauncher();
        var vm = CreateVm(client, launcher);

        await vm.PollAsync();

        Assert.True(vm.IsCoreAvailable);
        Assert.False(vm.IsEnabled);
        Assert.Contains("GetStatus", client.Calls);
        Assert.Contains("GetConfig", client.Calls);
        Assert.Equal("Выключено", vm.StatusText);
    }

    [Fact]
    public async Task PollAsync_Marks_Core_Unavailable_When_Pipe_Dead()
    {
        var client = new FakePipeClient { IsCoreAvailable = false };
        var launcher = new FakeLauncher();
        var vm = CreateVm(client, launcher);

        await vm.PollAsync();

        Assert.False(vm.IsCoreAvailable);
        Assert.Equal("Ядро недоступно, восстанавливаю…", vm.StatusText);
    }

    [Fact]
    public async Task Toggle_On_When_Core_Alive_Calls_ModuleToggle_And_RestartExplorer()
    {
        var client = new FakePipeClient
        {
            IsCoreAvailable = true,
            ConfigToReturn = new Config { Explorer = new ExplorerConfig { Enabled = false } },
        };
        var launcher = new FakeLauncher();
        var vm = CreateVm(client, launcher);

        await vm.PollAsync();
        vm.ToggleCommand.Execute(null);

        Assert.True(vm.IsEnabled);
        Assert.Contains("ModuleToggle:explorer:True", client.Calls);
        Assert.Contains("RestartExplorer", client.Calls);
        Assert.Empty(launcher.Calls);
    }

    [Fact]
    public async Task Toggle_Off_When_Core_Alive_Calls_ModuleToggle_False_And_RestartExplorer()
    {
        var client = new FakePipeClient
        {
            IsCoreAvailable = true,
            ConfigToReturn = new Config { Explorer = new ExplorerConfig { Enabled = true } },
        };
        var launcher = new FakeLauncher();
        var vm = CreateVm(client, launcher);

        await vm.PollAsync();
        vm.ToggleCommand.Execute(null);

        Assert.False(vm.IsEnabled);
        Assert.Contains("ModuleToggle:explorer:False", client.Calls);
        Assert.Contains("RestartExplorer", client.Calls);
    }

    [Fact]
    public void Toggle_On_When_Core_Dead_Launches_Loader()
    {
        var loaderPath = Path.Combine(Path.GetTempPath(), $"tcmab-loader-test-{Guid.NewGuid():N}.exe");
        File.WriteAllText(loaderPath, "dummy");

        try
        {
            var client = new FakePipeClient { IsCoreAvailable = false };
            var launcher = new FakeLauncher();
            var vm = CreateVm(client, launcher, loaderPath);

            vm.ToggleCommand.Execute(null);

            Assert.True(vm.IsEnabled);
            Assert.Single(launcher.Calls);
            Assert.Contains(loaderPath, launcher.Calls[0]);
            Assert.Contains("apply", launcher.Calls[0]);
        }
        finally
        {
            File.Delete(loaderPath);
        }
    }

    [Fact]
    public void Toggle_On_When_Core_Dead_And_Loader_Missing_Shows_Unavailable()
    {
        var client = new FakePipeClient { IsCoreAvailable = false };
        var launcher = new FakeLauncher();
        var vm = CreateVm(client, launcher);

        vm.ToggleCommand.Execute(null);

        Assert.False(vm.IsEnabled);
        Assert.Equal("Ядро недоступно", vm.StatusText);
        Assert.Empty(launcher.Calls);
    }

    [Fact]
    public async Task IsBusy_Blocks_Second_Toggle()
    {
        var client = new FakePipeClient
        {
            IsCoreAvailable = true,
            ConfigToReturn = new Config { Explorer = new ExplorerConfig { Enabled = true } },
            Slow = true,
        };
        var launcher = new FakeLauncher();
        var vm = CreateVm(client, launcher);

        await vm.PollAsync();

        var first = Task.Run(() => vm.ToggleCommand.Execute(null));
        await Task.Delay(100);

        Assert.True(vm.IsBusy);
        Assert.False(vm.ToggleCommand.CanExecute(null));

        await first;
    }

    private static MainViewModel CreateVm(IPipeClient client, IProcessLauncher launcher, string? loaderPath = null)
    {
        return new MainViewModel(client, launcher, loaderPath ?? DummyLoaderPath, enableAutoPoll: false, pollImmediately: false);
    }

    private sealed class FakePipeClient : IPipeClient
    {
        public bool IsCoreAvailable { get; set; }
        public Config? ConfigToReturn { get; set; }
        public List<string> Calls { get; } = new();
        public bool Slow { get; set; }

        public ConnectionState State { get; set; } = ConnectionState.Unknown;
        public string? LastError { get; set; }

        public Task<Config?> GetConfigAsync(CancellationToken cancellationToken = default)
        {
            Calls.Add("GetConfig");
            return Task.FromResult(ConfigToReturn);
        }

        public async Task<Status?> GetStatusAsync(CancellationToken cancellationToken = default)
        {
            Calls.Add("GetStatus");
            if (Slow)
                await Task.Delay(2000, cancellationToken);
            return IsCoreAvailable ? new Status() : null;
        }

        public Task<bool> SetConfigAsync(Config config, CancellationToken cancellationToken = default)
        {
            Calls.Add("SetConfig");
            return Task.FromResult(true);
        }

        public Task<bool> RestartExplorerAsync(bool force = false, CancellationToken cancellationToken = default)
        {
            Calls.Add("RestartExplorer");
            return Task.FromResult(true);
        }

        public Task<bool> ModuleToggleAsync(string module, bool enabled, CancellationToken cancellationToken = default)
        {
            Calls.Add($"ModuleToggle:{module}:{enabled}");
            return Task.FromResult(true);
        }
    }

    private sealed class FakeLauncher : IProcessLauncher
    {
        public List<string> Calls { get; } = new();

        public Task<bool> StartHiddenAsync(string fileName, string arguments)
        {
            Calls.Add($"StartHidden:{fileName}:{arguments}");
            return Task.FromResult(true);
        }
    }
}
