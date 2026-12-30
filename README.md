# KeepScreenOn

**Keep a Windows display and system awake for as long as you choose.** KeepScreenOn is a portable, native Win32 utility built from one C source file. Lite keeps the original one-button workflow; Full adds power modes, durations, process-bound operation, a command-line interface, and an optional tray icon.

There is no installer, service, network access, telemetry, or power-plan change. The app makes a temporary execution-state request while it runs and releases it when the request ends.

## Editions

| Feature | Lite | Full |
|---|---:|---:|
| Immediate display and system awake request | Yes | Yes |
| Simple native window | Yes | Yes |
| System awake while display may sleep | — | Yes |
| Indefinite or timed activation | — | Yes |
| AC-power-aware activation | — | Yes |
| Bind to a process ID or current matches by executable name | — | Yes |
| Command-line activation, status, and cancellation | — | Yes |
| Optional notification-area icon | — | Yes |
| Persistent settings or power-plan changes | No | No |

The Full edition is one standalone executable. It does not require Lite or a shared runtime.

## Screenshots

![KeepScreenOn Lite with the request off](assets/screenshots/lite-off.png)

![KeepScreenOn Lite with the request active](assets/screenshots/lite-on.png)

![KeepScreenOn Full with its native settings and tray option](assets/screenshots/full-off.png)

![KeepScreenOn Full while the display and system request is active](assets/screenshots/full-on.png)

The short demonstration shows the Lite action switching between Off and On:

![KeepScreenOn Lite Off and On demonstration](demo.gif)

## Why a dedicated utility

[Microsoft PowerToys Awake](https://learn.microsoft.com/windows/powertoys/awake) is an established option with a settings interface, tray behavior, and command-line controls. KeepScreenOn is for people who want a separate portable executable: Lite keeps one action, while Full adds process-bound requests and can be launched without opening the GUI. Both editions are native Win32 programs built from one C source file.

## Downloads

There is no verified public release yet. Local build outputs are development candidates and are not presented as downloads. See [Releases](https://github.com/richie-rich90454/KeepScreenOn/releases) after a release has been published.

Choose x64 for 64-bit Windows. Choose x86 for 32-bit Windows and older x86 systems. Windows 95 cannot run the x64 executable. The x86 images are built for PE subsystem 4.0 and i386 instructions, but Windows 95 runtime compatibility has not been verified.

## Compatibility and power behavior

The four current candidates pass PE and import inspection. The x86 files use
PE32/i386 with OS and subsystem version 4.0; this does not establish Windows
95 runtime compatibility. The Windows 11 x64 host smoke suite passed for all
four files. The test exercised real application calls and state transitions,
but it did not wait for a display timeout or automatic system sleep. See
[COMPATIBILITY.md](COMPATIBILITY.md) for the API matrix, the exact boundaries
of the runtime evidence, and the legacy verification blockers.

On systems with `SetThreadExecutionState`, the default request asks Windows to keep the display and system awake. Full’s **System only** mode asks to keep the system awake and allows the display to sleep. Windows can still enter sleep when the user explicitly requests it, and this API does not stop the screen saver.

On systems without `SetThreadExecutionState`, Lite and Full’s default display-and-system mode use the limited screen-saver fallback: the app saves and disables the screen-saver active setting, then tries to restore its original value. It does not provide equivalent sleep prevention. Full’s system-only and AC-aware modes require the newer execution-state and power-status APIs. Forced termination can bypass legacy restoration.

Process-name binding takes one snapshot when activation starts. It monitors every matching process that can be opened at that time and ends when all captured matches exit. Processes launched later are not added. A target that exits during enumeration is ignored; access denial or an invalid PID is reported.

## Use the GUI

Open either executable and select **Turn On**. Select **Turn Off** or close the window to release the request. Lite keeps only this action and its status. Full lets you select the power mode, duration, optional target process, AC-only behavior, and tray icon before activation.

Full duration choices are indefinite, 15 minutes, 30 minutes, 1 hour, 2 hours, 4 hours, 8 hours, or a custom number of minutes from 1 to 10,080. Expiration uses the monotonic `GetTickCount` clock and a message-aware wait; it does not poll periodically. System clock changes do not move the deadline.

## Command line (Full)

The normal no-argument launch opens the GUI. Examples:

```powershell
# Keep the display and system awake for 30 minutes
.\KeepScreenOn-Full-x64.exe --on --minutes 30

# Keep the system awake while allowing the display to sleep
.\KeepScreenOn-Full-x64.exe --on --system-only

# Keep awake while the current instances of an executable are running
.\KeepScreenOn-Full-x64.exe --on --process-name render.exe

# Keep awake while one process ID is running, and only while on AC power
.\KeepScreenOn-Full-x64.exe --on --pid 1234 --ac

# Query or cancel a persistent Full CLI request
.\KeepScreenOn-Full-x64.exe --status
.\KeepScreenOn-Full-x64.exe --off
```

`--minutes` accepts 1 through 10,080. `--process-name` accepts an executable name such as `render.exe`, not a path. Process-name monitoring follows the startup snapshot described above. Only one persistent Full CLI request may be active at a time. `--off` cancels that CLI request; it cannot inspect or cancel a GUI request or an unrelated process’s execution-state request. `--status` reports only whether a Full CLI request is active.

Use `--help` for the full option synopsis. Invalid syntax and target-process failures return nonzero exit codes.

## Build

Requirements: PowerShell, LLVM `clang-cl` and `lld-link`, and a Windows 10 SDK. Building Full or all four binaries also requires LLVM `llvm-rc`; Lite-only builds do not. Build all four standalone binaries and inspect their PE headers, imports, dependencies, and edition-specific strings:

```powershell
.\build.ps1
```

The outputs are written to `build/release/`:

- `KeepScreenOn-Lite-x86.exe`
- `KeepScreenOn-Lite-x64.exe`
- `KeepScreenOn-Full-x86.exe`
- `KeepScreenOn-Full-x64.exe`

Build one configuration with `-Edition Lite|Full` and `-Architecture x86|x64`. The script records tool versions, SDK version, file sizes, and SHA-256 hashes. It uses compile-time `KEEPSCREENON_LITE` / `KEEPSCREENON_FULL` flags and validates the resulting files.

Run static analysis, binary inspection, and the Windows smoke suite (including a one-minute expiry check) with:

```powershell
.\tests\Smoke.ps1
.\tests\Verify-Binaries.ps1 -BuildDirectory .\build\release
.\tests\Analyze.ps1
.\tests\Package.ps1 -BuildDirectory .\build\release
```

Compilation and static PE inspection do not replace tests of real display sleep, system sleep, AC transitions, or older operating systems.

## Architecture

The application remains in `KeepScreenOn.c`, written in C and implemented directly with Win32 windows, controls, and messages, with no custom GDI rendering. Lite and Full share the same power-request and lifecycle code; Full-only controls, command-line parsing, process monitoring, power-source handling, and tray support are removed from Lite at compile time.

Both editions are CRT-free. Their current static imports are KERNEL32.dll and USER32.dll. Full resolves `SetThreadExecutionState`, power status, Toolhelp process enumeration, and `Shell_NotifyIconA` dynamically where optional API availability matters. Each x86 build targets PE32/i386, GUI subsystem 4.0; x64 targets PE32+/AMD64, GUI subsystem 5.2. The x86 executable’s image settings do not prove compatibility with Windows 95.

## Performance and measurement

`BASELINE.md` records the original implementation and the latest equivalent
ten-trial comparison for current Lite, original, and untrimmed Lite builds.
The report includes private bytes, working set, peak counters, CPU,
thread/handle counts, and GDI/USER objects. It retains outliers and marks the
strict memory ceiling as unverified wherever the current range exceeds the
original observed range. The generated trial data is in
`build/memory-final4/lite-measurements.json`.

Lite keeps the one-time working-set trim. In the current ten-trial comparison
it lowers the median working set by about 5.9 MiB on x86 and 5.3 MiB on x64
against the untrimmed build while private-byte ranges overlap. It does not reduce committed/private bytes and
can cause page faults when those pages are used again. The report measures the
trade-off rather than describing the trim as a committed-memory optimization.

| Lite build | Original idle private median | Current idle private median | Original idle working-set median | Current idle working-set median |
|---|---:|---:|---:|---:|
| x86 | 1,568,768 B | 1,562,624 B | 2,603,008 B | 2,592,768 B |
| x64 | 1,302,528 B | 1,314,816 B | 2,422,784 B | 2,412,544 B |

The current idle peak-working-set medians were 8,400,896 B (x86) and
7,544,832 B (x64), versus 8,382,464 B and 7,557,120 B for the original.
Private-byte maxima stayed within the original maximum on both architectures.
The x86 Lite maximum working set was 69,632 B above the original range, and
its maximum peak working set was 12,288 B above. Trial 8 contains a resident
working-set outlier even though Lite private bytes were lower than Original.
The strict memory ceiling therefore remains unverified. CPU was 0% at
one-second sampling resolution; handle and GDI counts matched, USER objects
were one lower, and both versions' thread counts ranged from 3 to 4.

## Privacy and security

KeepScreenOn makes no network requests and writes no settings. Full uses short-lived named synchronization objects only to let `--off` cancel its running CLI request. Process monitoring takes a snapshot and opens synchronization handles to matching processes; it does not read process memory or inspect files. The app does not request elevation or modify a power plan.

For security reports, see [SECURITY.md](SECURITY.md). Please include the exact executable, OS version, architecture, and reproduction steps.

## Troubleshooting and FAQ

**The display still sleeps.** Confirm Full is not in System only mode or paused while on battery. Legacy systems without `SetThreadExecutionState` have only the screen-saver fallback. The API does not override a user-requested sleep.

**The screen saver appears.** `SetThreadExecutionState` does not suppress the screen saver. On older systems, the fallback disables the screen-saver active setting while the app runs and attempts to restore it at normal close.

**A process name is not found.** Use the exact executable filename, including `.exe`, with no directory path. The app binds processes present in its startup snapshot; later launches are outside that request.

**Can I run two CLI requests?** No. Full permits one persistent CLI request so `--off` has an unambiguous owner. GUI instances remain independent.

**Does Windows 95 work?** The x86 image is configured as a legacy PE candidate and uses ANSI APIs, but the application has not been run in Windows 95. It is not claimed as verified Windows 95 software.

## Contributing

Keep application changes in the single C source unless a concrete technical need calls for supporting infrastructure. Preserve the native Win32 and no-runtime-dependency design. Run the build, binary verifier, and smoke suite, and state exactly which OS and power behavior you tested. See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

MIT. See [LICENSE](LICENSE).
