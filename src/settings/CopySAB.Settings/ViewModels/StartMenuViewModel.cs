using CopySAB.Settings.Models;

namespace CopySAB.Settings.ViewModels;

public sealed class StartMenuViewModel : ViewModelBase
{
    private readonly StartMenuConfig _config;
    private readonly Action _onChanged;
    private bool _enabled;

    public StartMenuViewModel(StartMenuConfig config, Action onChanged)
    {
        _config = config;
        _onChanged = onChanged;
        _enabled = config.Enabled;
    }

    public bool Enabled
    {
        get => _enabled;
        set
        {
            if (SetProperty(ref _enabled, value))
            {
                _config.Enabled = value;
                _onChanged();
            }
        }
    }
}
