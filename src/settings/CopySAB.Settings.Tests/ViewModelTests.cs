using CopySAB.Settings.Models;
using CopySAB.Settings.ViewModels;
using Xunit;

namespace CopySAB.Settings.Tests;

public class ViewModelTests
{
    [Fact]
    public void Taskbar_PositionIndex_Maps_To_Config_Value()
    {
        var config = new Config();
        var vm = new TaskbarViewModel(config.Taskbar, () => { });

        Assert.Equal(0, vm.PositionIndex);

        vm.PositionIndex = 3;
        Assert.Equal(3, config.Taskbar.TaskbarPosition);

        vm.PositionIndex = -1;
        Assert.Equal(3, config.Taskbar.TaskbarPosition);

        vm.PositionIndex = 4;
        Assert.Equal(3, config.Taskbar.TaskbarPosition);
    }

    [Fact]
    public void Taskbar_Changes_Mark_Dirty()
    {
        var config = new Config();
        bool dirty = false;
        var vm = new TaskbarViewModel(config.Taskbar, () => dirty = true);

        vm.CombineButtons = true;
        Assert.True(dirty);

        dirty = false;
        vm.ShowLabels = false;
        Assert.True(dirty);

        dirty = false;
        vm.PositionIndex = 1;
        Assert.True(dirty);
    }

    [Fact]
    public void StartMenu_Changes_Mark_Dirty()
    {
        var config = new Config();
        bool dirty = false;
        var vm = new StartMenuViewModel(config.StartMenu, () => dirty = true);

        vm.Enabled = false;
        Assert.True(dirty);
    }

    [Fact]
    public void Explorer_Changes_Mark_Dirty()
    {
        var config = new Config();
        bool dirty = false;
        var vm = new ExplorerViewModel(config.Explorer, () => dirty = true);

        vm.Enabled = false;
        Assert.True(dirty);
    }

    [Fact]
    public void Setting_Same_Value_Does_Not_Raise_Dirty()
    {
        var config = new Config { Taskbar = { CombineButtons = false } };
        bool dirty = false;
        var vm = new TaskbarViewModel(config.Taskbar, () => dirty = true);

        vm.CombineButtons = false;
        Assert.False(dirty);
    }
}
