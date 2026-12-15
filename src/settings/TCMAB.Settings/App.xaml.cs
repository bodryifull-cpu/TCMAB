using System.Windows;
using TCMAB.Settings.Services;
using TCMAB.Settings.ViewModels;

namespace TCMAB.Settings;

public partial class App : Application
{
    protected override void OnStartup(StartupEventArgs e)
    {
        base.OnStartup(e);

        var pipeClient = new PipeClient();
        var viewModel = new MainViewModel(pipeClient);

        var window = new MainWindow { DataContext = viewModel };
        window.Closed += (_, _) => viewModel.Dispose();
        window.Show();
    }
}
