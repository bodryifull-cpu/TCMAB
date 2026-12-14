using CopySAB.Settings.Models;

namespace CopySAB.Settings.ViewModels;

public sealed class TaskbarViewModel : ViewModelBase
{
    private readonly TaskbarConfig _config;
    private readonly Action _onChanged;
    private bool _enabled;
    private bool _combineButtons;
    private bool _showLabels;
    private int _positionIndex;
    private bool _smallButtons;
    private bool _classicTray;

    public TaskbarViewModel(TaskbarConfig config, Action onChanged)
    {
        _config = config;
        _onChanged = onChanged;
        _enabled = config.Enabled;
        _combineButtons = config.CombineButtons;
        _showLabels = config.ShowLabels;
        _positionIndex = config.TaskbarPosition;
        _smallButtons = config.SmallButtons;
        _classicTray = config.ClassicTray;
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

    public bool CombineButtons
    {
        get => _combineButtons;
        set
        {
            if (SetProperty(ref _combineButtons, value))
            {
                _config.CombineButtons = value;
                _onChanged();
            }
        }
    }

    public bool ShowLabels
    {
        get => _showLabels;
        set
        {
            if (SetProperty(ref _showLabels, value))
            {
                _config.ShowLabels = value;
                _onChanged();
            }
        }
    }

    public bool SmallButtons
    {
        get => _smallButtons;
        set
        {
            if (SetProperty(ref _smallButtons, value))
            {
                _config.SmallButtons = value;
                _onChanged();
            }
        }
    }

    public bool ClassicTray
    {
        get => _classicTray;
        set
        {
            if (SetProperty(ref _classicTray, value))
            {
                _config.ClassicTray = value;
                _onChanged();
            }
        }
    }

    public int PositionIndex
    {
        get => _positionIndex;
        set
        {
            if (value is < 0 or > 3)
                return;

            if (SetProperty(ref _positionIndex, value))
            {
                _config.TaskbarPosition = value;
                _onChanged();
            }
        }
    }
}
