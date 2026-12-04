using System.Diagnostics;
using System.IO.MemoryMappedFiles;
using System.Reflection;
using petitplanet_fps_unlock.Resources;
using petitplanet_fps_unlock.Utility;

namespace petitplanet_fps_unlock.Service
{
    // Must match IPCStatus in UnlockerStub/dllmain.cpp
    public enum IpcStatus
    {
        None = 0,
        Error,
        Ready
    }

    /// <summary>
    /// Shared memory with the stub inside the game, plus the two ways of getting the stub in there:
    /// CreateRemoteThread right after we start the game (see <see cref="ProcessService"/>), or a
    /// SetWindowsHookEx window hook when the game was started by something else.
    /// </summary>
    public sealed class IpcService(ConfigService configService) : IDisposable
    {
        private const string SharedMemoryName = @"Global\9FAD22AF-F532-4128-86A1-F92E202980D5";
        private const int SharedMemorySize = 4096;
        private const string StubResourceName = "UnlockerStub.dll";
        private static readonly TimeSpan StubTimeout = TimeSpan.FromSeconds(20);

        // IPCData layout, see static_asserts in dllmain.cpp
        private const long StatusOffset = 0;      // int32, written by the stub
        private const long FramerateOffset = 4;   // int32, <= 0 means unlimited
        private const long PowerSaveOffset = 8;   // bool
        private const long UseMobileUIOffset = 9; // bool

        private readonly object _lock = new();
        private MemoryMappedFile? _sharedMemory;
        private MemoryMappedViewAccessor? _accessor;
        private IntPtr _stubModule = IntPtr.Zero;

        public IpcStatus Status
        {
            get
            {
                lock (_lock)
                    return _accessor == null ? IpcStatus.None : (IpcStatus)_accessor.ReadInt32(StatusOffset);
            }
        }

        public string StubPath { get; } = Path.Combine(AppContext.BaseDirectory, StubResourceName);

        /// <summary>Creates the shared memory and resets it. Must run before the stub is loaded into the game.</summary>
        public void Prepare()
        {
            lock (_lock) {
                _sharedMemory ??= MemoryMappedFile.CreateOrOpen(SharedMemoryName, SharedMemorySize, MemoryMappedFileAccess.ReadWrite);
                _accessor ??= _sharedMemory.CreateViewAccessor();
                _accessor.Write(StatusOffset, (int)IpcStatus.None);
            }

            Update();
            ExtractStub();
        }

        /// <summary>Publishes the current settings. Does not touch the status field, which belongs to the stub.</summary>
        public void Update()
        {
            var config = configService.Config;
            lock (_lock) {
                if (_accessor == null)
                    return;

                _accessor.Write(FramerateOffset, config.UnlimitedFPS ? 0 : config.FPSTarget);
                _accessor.Write(PowerSaveOffset, config.UsePowerSave);
                _accessor.Write(UseMobileUIOffset, config.UseMobileUI);
            }
        }

        public void OnGameExit()
        {
            lock (_lock)
                _accessor?.Write(StatusOffset, (int)IpcStatus.None);
        }

        /// <summary>
        /// Late load: installs a WH_GETMESSAGE hook on the game's window thread so Windows loads the stub into the game.
        /// The stub pins itself, so the hook is removed again once it reports back.
        /// </summary>
        public bool LoadWithWindowHook(IntPtr gameWindow, Process process)
        {
            if (_stubModule == IntPtr.Zero) {
                _stubModule = Native.LoadLibrary(StubPath);
                if (_stubModule == IntPtr.Zero) {
                    ShowError(string.Format(Strings.StubLoadFailedFormat, ProcessUtils.LastErrorText()));
                    return false;
                }
            }

            var stubWndProc = Native.GetProcAddress(_stubModule, "WndProc");
            var threadId = Native.GetWindowThreadProcessId(gameWindow, out _);
            if (stubWndProc == IntPtr.Zero || threadId == 0) {
                ShowError(Strings.StubHookResolveFailed);
                return false;
            }

            var hook = Native.SetWindowsHookEx(Native.WH_GETMESSAGE, stubWndProc, _stubModule, threadId);
            if (hook == IntPtr.Zero) {
                ShowError(string.Format(Strings.WindowHookFailedFormat, ProcessUtils.LastErrorText()));
                return false;
            }

            try {
                // wake the thread so it runs the hook (and loads the stub) right away
                if (!Native.PostThreadMessage(threadId, Native.WM_NULL, IntPtr.Zero, IntPtr.Zero)) {
                    ShowError(string.Format(Strings.PostMessageFailedFormat, ProcessUtils.LastErrorText()));
                    return false;
                }

                return WaitForStub(process);
            }
            finally {
                Native.UnhookWindowsHookEx(hook);
            }
        }

        /// <summary>Waits for the stub inside the game to report Ready or Error.</summary>
        public bool WaitForStub(Process process)
        {
            var stopwatch = Stopwatch.StartNew();
            while (true) {
                switch (Status) {
                    case IpcStatus.Ready:
                        return true;
                    case IpcStatus.Error:
                        return false; // the stub already showed the reason
                }

                if (process.HasExited)
                    return false;

                if (stopwatch.Elapsed > StubTimeout) {
                    ShowError(Strings.StubNoResponse);
                    return false;
                }

                Thread.Sleep(250);
            }
        }

        private void ExtractStub()
        {
            using var stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(StubResourceName);
            if (stream == null)
                return;

            try {
                if (File.Exists(StubPath)) {
                    using var file = new FileStream(StubPath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
                    if (file.Length == stream.Length && ContentEquals(stream, file))
                        return;
                }

                stream.Seek(0, SeekOrigin.Begin);
                using var output = new FileStream(StubPath, FileMode.Create, FileAccess.Write);
                stream.CopyTo(output);
            }
            catch (IOException) {
                // in use by a running game: the loaded copy is what will be used anyway
            }
            catch (UnauthorizedAccessException) {
            }
        }

        private static bool ContentEquals(Stream a, Stream b)
        {
            a.Seek(0, SeekOrigin.Begin);
            Span<byte> bufferA = stackalloc byte[4096];
            Span<byte> bufferB = stackalloc byte[4096];
            while (true) {
                var readA = a.ReadAtLeast(bufferA, bufferA.Length, throwOnEndOfStream: false);
                var readB = b.ReadAtLeast(bufferB, bufferB.Length, throwOnEndOfStream: false);
                if (readA != readB || !bufferA[..readA].SequenceEqual(bufferB[..readB]))
                    return false;
                if (readA == 0)
                    return true;
            }
        }

        private static void ShowError(string message)
            => MessageBox.Show(message, Strings.Error, MessageBoxButtons.OK, MessageBoxIcon.Error);

        public void Dispose()
        {
            _accessor?.Dispose();
            _sharedMemory?.Dispose();
            if (_stubModule != IntPtr.Zero)
                Native.FreeLibrary(_stubModule);
        }
    }
}
