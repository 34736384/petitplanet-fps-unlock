using System.Diagnostics;
using System.Reflection;
using System.Security.Principal;
using petitplanet_fps_unlock.Resources;
using petitplanet_fps_unlock.Service;

namespace petitplanet_fps_unlock
{
    internal static class Program
    {
        private const string MutexName = "13E0B793-8D61-40F9-A236-DA727D9F2634";
        private const string EventName = "F4EC536F-3288-43CC-B08E-829BD40BD6B9";

        public static Version Version { get; } = Assembly.GetExecutingAssembly().GetName().Version ?? new Version(1, 0, 0);

        [STAThread]
        private static void Main()
        {
            if (File.Exists(Path.Combine(AppContext.BaseDirectory, ProcessService.GameExeName)) || File.Exists(ProcessService.GameExeName)) {
                MessageBox.Show(Strings.UnlockerInGameFolder, Strings.Error, MessageBoxButtons.OK, MessageBoxIcon.Error);
                return;
            }

            using var mutex = new Mutex(true, MutexName, out var isFirst);
            if (!isFirst) {
                // second instance: ask the running one to come back from the tray
                try {
                    using var evt = EventWaitHandle.OpenExisting(EventName);
                    evt.Set();
                }
                catch {
                    // ignored
                }
                return;
            }

            if (!IsAdministrator()) {
                // release the mutex first so the elevated instance becomes the first instance
                mutex.ReleaseMutex();
                mutex.Dispose();
                try {
                    Process.Start(new ProcessStartInfo
                    {
                        FileName = Application.ExecutablePath,
                        UseShellExecute = true,
                        Verb = "runas"
                    });
                }
                catch {
                    // ignored (UAC prompt cancelled)
                }
                return;
            }

            using var showEvent = new EventWaitHandle(false, EventResetMode.AutoReset, EventName);
            _ = Task.Run(() => {
                while (showEvent.WaitOne()) {
                    var form = Application.OpenForms.OfType<MainForm>().FirstOrDefault();
                    if (form is { IsHandleCreated: true })
                        form.RestoreFromTray();
                }
            });

            ApplicationConfiguration.Initialize();

            var configService = new ConfigService();
            using var ipcService = new IpcService(configService);
            using var processService = new ProcessService(configService, ipcService);
            Application.Run(new MainForm(configService, processService));
        }

        private static bool IsAdministrator()
        {
            using var identity = WindowsIdentity.GetCurrent();
            return new WindowsPrincipal(identity).IsInRole(WindowsBuiltInRole.Administrator);
        }
    }
}
