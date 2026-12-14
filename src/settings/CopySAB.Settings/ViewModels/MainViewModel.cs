using System.Windows;
using CopySAB.Settings.Models;
using CopySAB.Settings.Services;

namespace CopySAB.Settings.ViewModels;

public sealed class MainViewModel : ViewModelBase, IDisposable
{
    private readonly IPipeClient _pipeClient;
    private Config _config = new();
    private bool _isDirty;
    private bool _isBusy;
    private bool _isCoreAvailable;
    private string _statusText = "Проверка подключения...";
    private string? _coreVersion;

    public MainViewModel(IPipeClient pipeClient)
    {
        _pipeClient = pipeClient;

        Taskbar = new TaskbarViewModel(_config.Taskbar, OnConfigChanged);
        StartMenu = new StartMenuViewModel(_config.StartMenu, OnConfigChanged);
        Explorer = new ExplorerViewModel(_config.Explorer, OnConfigChanged);

        ApplyCommand = new RelayCommand(_ => _ = ApplyAsync(), _ => IsDirty && !IsBusy && IsCoreAvailable);
        RefreshCommand = new RelayCommand(_ => _ = RefreshAsync(), _ => !IsBusy);
        RestartExplorerCommand = new RelayCommand(_ => _ = RestartExplorerAsync(), _ => !IsBusy && IsCoreAvailable);

        _ = RefreshAsync();
    }

    public TaskbarViewModel Taskbar { get; private set; }
    public StartMenuViewModel StartMenu { get; private set; }
    public ExplorerViewModel Explorer { get; private set; }

    public RelayCommand ApplyCommand { get; }
    public RelayCommand RefreshCommand { get; }
    public RelayCommand RestartExplorerCommand { get; }

    public bool IsDirty
    {
        get => _isDirty;
        private set
        {
            if (SetProperty(ref _isDirty, value))
                ApplyCommand.RaiseCanExecuteChanged();
        }
    }

    public bool IsBusy
    {
        get => _isBusy;
        private set
        {
            if (SetProperty(ref _isBusy, value))
            {
                ApplyCommand.RaiseCanExecuteChanged();
                RefreshCommand.RaiseCanExecuteChanged();
                RestartExplorerCommand.RaiseCanExecuteChanged();
                OnPropertyChanged(nameof(IsInputEnabled));
            }
        }
    }

    public bool IsCoreAvailable
    {
        get => _isCoreAvailable;
        private set
        {
            if (SetProperty(ref _isCoreAvailable, value))
            {
                ApplyCommand.RaiseCanExecuteChanged();
                RestartExplorerCommand.RaiseCanExecuteChanged();
                OnPropertyChanged(nameof(IsInputEnabled));
                OnPropertyChanged(nameof(CoreUnavailableMessageVisibility));
            }
        }
    }

    public bool IsInputEnabled => !IsBusy && IsCoreAvailable;

    public string StatusText
    {
        get => _statusText;
        private set => SetProperty(ref _statusText, value);
    }

    public string? CoreVersion
    {
        get => _coreVersion;
        private set => SetProperty(ref _coreVersion, value);
    }

    public Visibility CoreUnavailableMessageVisibility => IsCoreAvailable ? Visibility.Collapsed : Visibility.Visible;

    private void OnConfigChanged()
    {
        IsDirty = true;
    }

    private async Task ApplyAsync()
    {
        if (!IsDirty || IsBusy)
            return;

        IsBusy = true;
        StatusText = "Применение настроек...";

        try
        {
            var success = await _pipeClient.SetConfigAsync(_config);
            if (success)
            {
                IsDirty = false;
                await RefreshStatusAsync();
                StatusText = "Настройки применены";
            }
            else
            {
                StatusText = $"Ошибка применения: {_pipeClient.LastError ?? "unknown"}";
            }
        }
        catch (Exception ex)
        {
            StatusText = $"Ошибка: {ex.Message}";
        }
        finally
        {
            IsBusy = false;
        }
    }

    private async Task RefreshAsync()
    {
        if (IsBusy)
            return;

        IsBusy = true;
        StatusText = "Обновление...";

        try
        {
            var config = await _pipeClient.GetConfigAsync();
            if (config is not null)
            {
                _config = config;
                Taskbar = new TaskbarViewModel(_config.Taskbar, OnConfigChanged);
                StartMenu = new StartMenuViewModel(_config.StartMenu, OnConfigChanged);
                Explorer = new ExplorerViewModel(_config.Explorer, OnConfigChanged);
                IsCoreAvailable = true;
                IsDirty = false;
                OnPropertyChanged(nameof(Taskbar));
                OnPropertyChanged(nameof(StartMenu));
                OnPropertyChanged(nameof(Explorer));
            }
            else
            {
                IsCoreAvailable = false;
            }

            await RefreshStatusAsync();
        }
        catch (Exception ex)
        {
            IsCoreAvailable = false;
            StatusText = $"Ошибка подключения: {ex.Message}";
        }
        finally
        {
            IsBusy = false;
        }
    }

    private async Task RefreshStatusAsync()
    {
        try
        {
            var status = await _pipeClient.GetStatusAsync();
            if (status is not null)
            {
                CoreVersion = status.CoreVersion;
                IsCoreAvailable = true;
                StatusText = $"Подключено к ядру{(string.IsNullOrEmpty(CoreVersion) ? "" : $" {CoreVersion}")}";
            }
            else
            {
                IsCoreAvailable = false;
                CoreVersion = null;
                StatusText = $"Ядро не отвечает ({_pipeClient.LastError ?? "неизвестно"})";
            }
        }
        catch (Exception ex)
        {
            IsCoreAvailable = false;
            CoreVersion = null;
            StatusText = $"Ошибка подключения: {ex.Message}";
        }
    }

    private async Task RestartExplorerAsync()
    {
        var result = MessageBox.Show(
            "Перезапустить Проводник Windows? Все открытые окна Проводника будут закрыты.",
            "Подтверждение",
            MessageBoxButton.YesNo,
            MessageBoxImage.Question);

        if (result != MessageBoxResult.Yes)
            return;

        IsBusy = true;
        StatusText = "Перезапуск Проводника...";

        try
        {
            var success = await _pipeClient.RestartExplorerAsync();
            StatusText = success ? "Проводник перезапущен" : $"Ошибка перезапуска: {_pipeClient.LastError ?? "unknown"}";
        }
        catch (Exception ex)
        {
            StatusText = $"Ошибка: {ex.Message}";
        }
        finally
        {
            IsBusy = false;
        }
    }

    public void Dispose()
    {
        if (_pipeClient is IDisposable disposable)
            disposable.Dispose();
    }
}
