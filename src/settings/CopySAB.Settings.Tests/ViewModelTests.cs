using CopySAB.Settings.Models;
using CopySAB.Settings.ViewModels;
using Xunit;

namespace CopySAB.Settings.Tests;

public class ViewModelTests
{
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
        var config = new Config { Explorer = { Enabled = true } };
        bool dirty = false;
        var vm = new ExplorerViewModel(config.Explorer, () => dirty = true);

        vm.Enabled = true;
        Assert.False(dirty);
    }
}
