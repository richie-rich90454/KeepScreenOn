# KeepScreenOn

KeepScreenOn is a small native Windows utility that asks Windows to keep the display and system awake while it is active. The application is written in one C source file and uses the Win32 API directly.

The current source is the original one-window toggle application. The planned Lite/Full split, command-line interface, timed operation, process monitoring, and release downloads are not implemented yet.

## Current behavior

Run the application and select **Turn On** to make a power request. Select **Turn Off** or close the window to release the request.

On systems where [`SetThreadExecutionState`](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setthreadexecutionstate) is available, KeepScreenOn requests both display and system activity. Windows can still enter sleep when the user explicitly asks it to, and this API does not suppress the screen saver.

On older systems where that API is absent, the application has a legacy fallback that disables the screen saver and restores its previous active setting on normal deactivation or close. This fallback does not provide equivalent system-sleep protection. A crash or forced termination can prevent the setting from being restored.

The GUI reports **Saver off only** when it uses that legacy path. A failed request or restore is shown in the status line instead of being reported as successful.

## Compatibility

The documented `SetThreadExecutionState` API path is supported on Windows XP and later. Older Windows versions use the limited fallback described above. Windows 95, Windows 98/ME, and Windows NT 4.0 power behavior has not been runtime-verified, so this project does not currently claim Windows 95 compatibility.

The x64 executable cannot run on Windows 95. The pre-existing `KeepScreenOn32.exe` in the workspace has a PE subsystem version of 6.0 and does not meet the Windows 95 target. The current build script emits an x86 PE subsystem 4.0 candidate, but its runtime has not been tested on Windows 95. See [the measured baseline](BASELINE.md) for artifact metadata and the compatibility audit.

## Build

The build script requires PowerShell, `clang-cl`, `lld-link`, and a Windows 10 SDK. It creates CRT-free x86 and x64 builds from the same `KeepScreenOn.c` file.

```powershell
.\build.ps1
```

The script writes `build/lite/KeepScreenOn-Lite-x86.exe` and `build/lite/KeepScreenOn-Lite-x64.exe`. The x86 image targets PE subsystem 4.0 and i386 instructions; the x64 image targets subsystem 5.2. Both import only `KERNEL32.dll` and `USER32.dll`; the optional power and working-set functions are resolved dynamically. These header and import checks do not prove Windows 95 runtime compatibility.

## Memory measurements

The original and updated x86/x64 executables were measured on one 64-bit Windows host in repeated runs. Idle CPU was 0% at the sampling resolution. Private bytes, working set, peak counters, handle counts, and object counts are recorded separately, with the procedure and artifact hashes in [BASELINE.md](BASELINE.md). The x64 samples stayed within the original same-session ranges. One x86 peak-working-set sample was 8 KiB above the observed original maximum and remains under investigation.

Those measurements describe the local baseline only. They do not establish resource use on another Windows version, compiler, or machine. The source retains the original single working-set trim after startup to stay within the measured working-set ceiling. Private bytes and executable size are reported separately because trimming resident pages does not reduce committed memory.

## Privacy and system changes

The source makes no network calls, telemetry calls, account requests, or persistent configuration writes. It does not modify a power plan. The legacy fallback temporarily changes the screen-saver active setting and restores the prior value during normal shutdown.

## Project status

The current source builds the original one-window behavior for x86 and x64. The compile-time Lite/Full switch and Full features, Windows 95 runtime tests, automated CI, release assets, screenshots, and WinGet manifests are not ready. The build output is local and is not a published release. No compatibility or sleep-prevention behavior should be inferred from a successful compile alone.

## License

MIT. See [LICENSE](LICENSE).
