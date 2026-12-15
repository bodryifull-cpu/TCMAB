using System.IO;
using System.Windows;
using System.Windows.Threading;
using TCMAB.Settings.Models;
using TCMAB.Settings.Services;

namespace TCMAB.Settings.ViewModels;

public sealed class MainViewModel : ViewModelBase, IDisposable
{
    private readonly IPipeClient _pipeClient;
    private readonly IProcessLauncher _launcher;
    private readonly DispatcherTimer? _timer;
    private readonly string _loaderPath;

    private bool _isEnabled;
    private bool _isBusy;
    private bool _isCoreAvailable;
    private bool _loaderMissing;
    private string _statusText = "Проверка подключения…";
    private DateTime _lastLoaderAttempt = DateTime.MinValue;
    private bool _isDisposed;

    public MainViewModel(IPipeClient pipeClient)
        : this(pipeClient, new ProcessLauncher())
    {
    }

    public MainViewModel(IPipeClient pipeClient, IProcessLauncher launcher)
        : this(pipeClient, launcher, Path.Combine(AppContext.BaseDirectory, "tcmab-loader.exe"), enableAutoPoll: true, pollImmediately: true)
    {
    }

    public MainViewModel(IPipeClient pipeClient, IProcessLauncher launcher, string loaderPath, bool enableAutoPoll = true, bool pollImmediately = true)
    {
        _pipeClient = pipeClient;
        _launcher = launcher;
        _loaderPath = loaderPath;

        ToggleCommand = new RelayCommand(_ => _ = ToggleAsync(), _ => !IsBusy);

        if (enableAutoPoll && Application.Current?.Dispatcher is not null)
        {
            _timer = new DispatcherTimer(
                TimeSpan.FromSeconds(3),
                DispatcherPriority.Background,
                (_, _) => _ = PollAsync(),
                Application.Current.Dispatcher);
            _timer.Start();
        }

        if (pollImmediately)
            _ = PollAsync();
    }

    public RelayCommand ToggleCommand { get; }

    public bool IsEnabled
    {
        get => _isEnabled;
        private set
        {
            if (SetProperty(ref _isEnabled, value))
                UpdateStatusText();
        }
    }

    public bool IsBusy
    {
        get => _isBusy;
        private set
        {
            if (SetProperty(ref _isBusy, value))
            {
                ToggleCommand.RaiseCanExecuteChanged();
                OnPropertyChanged(nameof(IsNotBusy));
                UpdateStatusText();
            }
        }
    }

    public bool IsNotBusy => !IsBusy;

    public bool IsCoreAvailable
    {
        get => _isCoreAvailable;
        private set
        {
            if (SetProperty(ref _isCoreAvailable, value))
                UpdateStatusText();
        }
    }

    public string StatusText
    {
        get => _statusText;
        private set => SetProperty(ref _statusText, value);
    }

    public async Task PollAsync()
    {
        if (IsBusy)
            return;

        try
        {
            var status = await _pipeClient.GetStatusAsync();
            if (status is not null)
            {
                IsCoreAvailable = true;
                _loaderMissing = false;

                var config = await _pipeClient.GetConfigAsync();
                if (config is not null)
                {
                    IsEnabled = config.Explorer.Enabled;
                }
            }
            else
            {
                IsCoreAvailable = false;
            }
        }
        catch (Exception ex)
        {
            IsCoreAvailable = false;
            StatusText = $"Ошибка подключения: {ex.Message}";
        }
        finally
        {
            UpdateStatusText();
        }
    }

    private async Task ToggleAsync()
    {
        if (IsBusy)
            return;

        var target = !IsEnabled;
        IsBusy = true;

        try
        {
            var status = await _pipeClient.GetStatusAsync();
            if (status is not null)
            {
                await _pipeClient.ModuleToggleAsync("explorer", target);
                await _pipeClient.RestartExplorerAsync();
                IsEnabled = target;
            }
            else if (target)
            {
                var started = await TryStartLoaderAsync();
                if (started)
                    IsEnabled = target;
            }
        }
        catch (Exception ex)
        {
            StatusText = $"Ошибка: {ex.Message}";
        }
        finally
        {
            IsBusy = false;
            UpdateStatusText();
        }
    }

    private async Task<bool> TryStartLoaderAsync()
    {
        if (!File.Exists(_loaderPath))
        {
            _loaderMissing = true;
            return false;
        }

        if (DateTime.UtcNow - _lastLoaderAttempt < TimeSpan.FromSeconds(15))
            return false;

        _lastLoaderAttempt = DateTime.UtcNow;
        _loaderMissing = false;
        return await _launcher.StartHiddenAsync(_loaderPath, "apply");
    }

    private void UpdateStatusText()
    {
        if (IsBusy)
        {
            StatusText = "Применяю… Проводник перезапустится";
        }
        else if (!IsCoreAvailable && _loaderMissing)
        {
            StatusText = "Ядро недоступно";
        }
        else if (!IsCoreAvailable)
        {
            StatusText = "Ядро недоступно, восстанавливаю…";
        }
        else
        {
            StatusText = IsEnabled ? "Включено" : "Выключено";
        }
    }

    public void Dispose()
    {
        if (_isDisposed)
            return;

        _isDisposed = true;
        _timer?.Stop();

        if (_pipeClient is IDisposable disposable)
            disposable.Dispose();
    }
}
