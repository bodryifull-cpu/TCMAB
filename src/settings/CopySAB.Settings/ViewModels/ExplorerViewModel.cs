using CopySAB.Settings.Models;

namespace CopySAB.Settings.ViewModels;

public sealed class ExplorerViewModel : ViewModelBase
{
    private readonly ExplorerConfig _config;
    private readonly Action _onChanged;
    private bool _enabled;

    public ExplorerViewModel(ExplorerConfig config, Action onChanged)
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
