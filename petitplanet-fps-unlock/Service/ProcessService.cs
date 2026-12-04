using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
using petitplanet_fps_unlock.Model;
using petitplanet_fps_unlock.Resources;
using petitplanet_fps_unlock.Utility;

namespace petitplanet_fps_unlock.Service
{
    public sealed class ProcessService : IDisposable
    {
        public const string GameExeName = "PetitPlanet.exe";
        public const string GameProcessName = "PetitPlanet";
        public const string GameDataFolder = "PetitPlanet_Data";

        // Config.Priority index -> priority class (matches the combo box order in SettingsForm)
        private static readonly uint[] PriorityClasses =
        [
            0x00000100, // Realtime
            0x00000080, // High
            0x00008000, // Above normal
            0x00000020, // Normal
            0x00004000, // Below normal
            0x00000040, // Idle
        ];

        private readonly CancellationTokenSource _cts = new();
        private readonly Config _config;
        private readonly IpcService _ipcService;

        private IntPtr _gameHandle = IntPtr.Zero;
        private int _gamePid;
        private bool _stubInjectedAtStart;

        /// <summary>Raised on a background thread when the game started by the unlocker exits and AutoClose is on.</summary>
        public event Action? AutoCloseRequested;

        public ProcessService(ConfigService configService, IpcService ipcService)
        {
            _config = configService.Config;
            _ipcService = ipcService;

            _ = Task.Run(UnlockerPoll, _cts.Token);
        }

        public bool StartGame()
        {
            if (!File.Exists(_config.GamePath)) {
                ShowError(Strings.GamePathInvalid);
                return false;
            }

            if (IsGameRunning()) {
                ShowError(Strings.GameAlreadyRunning);
                return false;
            }

            if (_gameHandle != IntPtr.Zero) {
                Native.CloseHandle(_gameHandle);
                _gameHandle = IntPtr.Zero;
            }

            // The stub opens the shared memory as soon as it is loaded, so it has to exist before the game starts.
            _ipcService.Prepare();

            var si = new STARTUPINFO { cb = Marshal.SizeOf<STARTUPINFO>() };
            var creationFlags = _config.SuspendLoad ? Native.CREATE_SUSPENDED : 0u;
            var gameFolder = Path.GetDirectoryName(_config.GamePath);

            if (!Native.CreateProcess(_config.GamePath, BuildCommandLine(), IntPtr.Zero, IntPtr.Zero, false, creationFlags,
                    IntPtr.Zero, gameFolder, ref si, out var pi)) {
                ShowError(string.Format(Strings.CreateProcessFailedFormat, ProcessUtils.LastErrorText()));
                return false;
            }

            if (!Native.SetPriorityClass(pi.hProcess, PriorityClasses[_config.Priority]))
                Debug.WriteLine($"SetPriorityClass failed {ProcessUtils.LastErrorText()}");

            // Load the stub from the start. If this fails the poll loop falls back to the window hook.
            _stubInjectedAtStart = ProcessUtils.InjectDll(pi.hProcess, _ipcService.StubPath, out var stubError);
            if (!_stubInjectedAtStart)
                Debug.WriteLine($"Stub injection failed, using window hook later: {stubError}");

#if !RELEASEMIN
            foreach (var dll in _config.DllList) {
                if (!ProcessUtils.InjectDll(pi.hProcess, dll, out var error)) {
                    ShowError(string.Format(Strings.DllInjectionFailedFormat, Path.GetFileName(dll), error));
                    break;
                }
            }
#endif

            if (_config.SuspendLoad)
                Native.ResumeThread(pi.hThread);

            _gamePid = pi.dwProcessId;
            _gameHandle = pi.hProcess;

            Native.CloseHandle(pi.hThread);
            return true;
        }

        private bool IsGameRunning()
        {
            if (_gameHandle != IntPtr.Zero && Native.GetExitCodeProcess(_gameHandle, out var exitCode) && exitCode == Native.STILL_ACTIVE)
                return true;

            // also catch a game started by the launcher or a previous unlocker session
            var processes = Process.GetProcessesByName(GameProcessName);
            foreach (var process in processes)
                process.Dispose();
            return processes.Length > 0;
        }

        private async Task UnlockerPoll()
        {
            var token = _cts.Token;
            try {
                while (!token.IsCancellationRequested) {
                    await Task.Delay(1000, token);

                    using var process = Process.GetProcessesByName(GameProcessName).FirstOrDefault();
                    if (process == null)
                        continue;

                    var started = await AttachAsync(process, token);
                    if (started) {
                        while (!process.HasExited && !token.IsCancellationRequested) {
                            _ipcService.Update();
                            await Task.Delay(62, token);
                        }
                    }
                    else {
                        // don't retry against the same process, wait for the next one
                        await process.WaitForExitAsync(token);
                    }

                    if (process.Id == _gamePid && _config.AutoClose) {
                        AutoCloseRequested?.Invoke();
                        return;
                    }

                    _ipcService.OnGameExit();
                    await Task.Delay(5000, token);
                }
            }
            catch (OperationCanceledException) {
            }
        }

        /// <summary>Gets the stub running in the game: either already injected by <see cref="StartGame"/>, or late loaded with a window hook.</summary>
        private async Task<bool> AttachAsync(Process process, CancellationToken token)
        {
            if (process.Id == _gamePid && _stubInjectedAtStart)
                return await Task.Run(() => _ipcService.WaitForStub(process), token);

            // Started by something else (or early injection failed): wait for the game window, then hook it.
            IntPtr window;
            while (!ProcessUtils.IsWindowDrawing(window = ProcessUtils.FindUnityWindow(process.Id))) {
                if (process.HasExited)
                    return false;
                await Task.Delay(1000, token);
            }

            if (process.Id != _gamePid)
                _ipcService.Prepare();

            return await Task.Run(() => _ipcService.LoadWithWindowHook(window, process), token);
        }

        private string BuildCommandLine()
        {
            var commandLine = new StringBuilder($"\"{_config.GamePath}\" ");
            if (_config.PopupWindow)
                commandLine.Append("-popupwindow ");

            if (_config.UseCustomRes)
                commandLine.Append($"-screen-width {_config.CustomResX} -screen-height {_config.CustomResY} ");

            commandLine.Append($"-screen-fullscreen {(_config.Fullscreen ? 1 : 0)} ");
            if (_config.Fullscreen)
                commandLine.Append($"-window-mode {(_config.IsExclusiveFullscreen ? "exclusive" : "borderless")} ");

            commandLine.Append($"-monitor {_config.MonitorNum} ");
            commandLine.Append(_config.AdditionalCommandLine);
            return commandLine.ToString().TrimEnd();
        }

        private static void ShowError(string message)
            => MessageBox.Show(message, Strings.Error, MessageBoxButtons.OK, MessageBoxIcon.Error);

        public void Dispose()
        {
            _cts.Cancel();
            if (_gameHandle != IntPtr.Zero) {
                Native.CloseHandle(_gameHandle);
                _gameHandle = IntPtr.Zero;
            }
        }
    }
}
