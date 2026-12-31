# KeepScreenOn

**Keep a Windows display and system awake for as long as you choose.** KeepScreenOn is a portable, native Win32 utility written in C and split into small source modules. Lite keeps the original one-button workflow; Full adds power modes, durations, process-bound operation, a command-line interface, and an optional tray icon.

There is no installer, service, network access, telemetry, or power-plan change. The app makes a temporary execution-state request while it runs and releases it when the request ends.

## Editions

| Feature | Lite | Full |
|---|---:|---:|
| Immediate display and system awake request | Yes | Yes |
| Simple native window | Yes | Yes |
| Shared on/off state across Lite and Full GUI windows | Yes | Yes |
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

[Microsoft PowerToys Awake](https://learn.microsoft.com/windows/powertoys/awake) is an established option with a settings interface, tray behavior, and command-line controls. KeepScreenOn is for people who want a separate portable executable: Lite keeps one action, while Full adds process-bound requests and can be launched without opening the GUI. The source modules compile together as one optimized C translation unit.

## Downloads

Download the four standalone executables and portable ZIPs from the [KeepScreenOn v1.0.2 release](https://github.com/richie-rich90454/KeepScreenOn/releases/tag/v1.0.2). The release also includes source, build and PE reports, release notes, and SHA-256 checksums.

Choose x64 for 64-bit Windows. Choose x86 for 32-bit Windows and older x86 systems. Windows 95 cannot run the x64 executable. The x86 images are built for PE subsystem 4.0 and i386 instructions, but Windows 95 runtime compatibility has not been verified.

## Compatibility and power behavior

The four v1.0.0 binaries passed local and hosted PE and import inspection. The x86 files use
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

Open either executable and select **Turn On**. Select **Turn Off** or close the window to release the request. Lite shows a centered status and the credit line “KeepScreenOn by richie-rich90454 written in 2026.” Lite and Full GUI windows in the same Windows session share one active request: every open window updates its status, and selecting **Turn Off** in any window toggles the active request. Full lets you select the power mode, duration, optional target process, AC-only behavior, and tray icon before activation. While another window owns a request, Full keeps Mode and Duration unavailable in both the main window and tray menu.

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

`--minutes` accepts 1 through 10,080. `--process-name` accepts an executable name such as `render.exe`, not a path. Process-name monitoring follows the startup snapshot described above. Only one persistent Full CLI request may be active at a time. `--off` cancels that CLI request; it cannot inspect or cancel a GUI request or an unrelated process’s execution-state request. `--status` reports only whether a Full CLI request is active. GUI requests use their own shared Lite/Full window state.

Use `--help` for the full option synopsis. Invalid syntax and target-process failures return nonzero exit codes.

## Build

Requirements: CMake 3.25 or newer, Ninja, LLVM `clang-cl` and `lld-link`, and a Windows 10 SDK. Full builds also need `llvm-rc`; Lite-only builds do not. The release configuration uses Clang `-Oz` and no CRT. Build the four standalone binaries:

```powershell
cmake --preset windows-release
cmake --build --preset windows-release --parallel
```

The outputs are written to `build/release/`:

- `KeepScreenOn-Lite-x86.exe`
- `KeepScreenOn-Lite-x64.exe`
- `KeepScreenOn-Full-x86.exe`
- `KeepScreenOn-Full-x64.exe`

Use the CMake presets for all configure and build operations. To build one target only, select it by name:

```sh
cmake --build --preset windows-release --target KeepScreenOn-Full-x64 --parallel
```

Run PE validation, Clang static analysis, and the Windows smoke suite (including a one-minute expiry check) with:

```sh
ctest --preset windows-release --parallel 1
```

PowerShell scripts under `tests/` support CTest and release packaging on Windows; they are not build entry points. The `windows-ci` preset also builds and tests the isolated restore-retry executable. GitHub Actions runs the checks on pushes and pull requests. Pushing a tag that matches `VERSION` builds, validates, packages, and publishes the release assets automatically.

Compilation and static PE inspection do not replace tests of real display sleep, system sleep, AC transitions, or older operating systems.

## Architecture

The implementation is organized in `src/core`, `src/lite`, `src/full`, `src/ui`, and `src/app`. `KeepScreenOn.c` includes those modules in one translation unit so Clang can optimize across module boundaries. Lite remains byte-for-byte identical to v1.0.1. Full keeps the same image sizes and corrects tray state labels and disabled settings while another instance owns the request. Lite and Full share power-request and lifecycle code; Full-only controls, command-line parsing, process monitoring, power-source handling, and tray support are removed from Lite at compile time.

Both editions are CRT-free. Their current static imports are KERNEL32.dll and USER32.dll. Full resolves `SetThreadExecutionState`, power status, Toolhelp process enumeration, and `Shell_NotifyIconA` dynamically where optional API availability matters. A session-local mutex elects one GUI request owner; native window messages forward toggles and share status without a polling timer or worker thread. Each x86 build targets PE32/i386, GUI subsystem 4.0; x64 targets PE32+/AMD64, GUI subsystem 5.2. The x86 executable’s image settings do not prove compatibility with Windows 95.

## Performance and measurement

`BASELINE.md` records the original implementation, Lite's ten-trial
comparison, and v1.0.1's twenty-run interleaved memory comparison against v1.0.0.
The v1.0.2 Lite images have the same hashes as v1.0.1, so these tray-only Full
changes add no Lite runtime or memory cost.
Measurements include private bytes, current and peak working sets, private
working set, CPU, page faults, thread/handle counts, and GDI/USER objects. The
strict historical Lite ceiling remains unverified where older observed ranges
exceed the original range.

The event-driven GUI sync adds no worker thread, timer, or idle CPU work. The
ten-trial Lite comparison measured 0% CPU at one-second resolution in idle and
active states. The process that owns an active GUI request holds one extra
mutex handle; remote GUI instances do not keep a handle open.

| State | Architecture | Original private median | Lite private median | Original working-set median | Lite working-set median |
|---|---|---:|---:|---:|---:|
| Idle | x86 | 1,568,768 B | 1,560,576 B | 2,603,008 B | 2,598,912 B |
| Active | x86 | 1,568,768 B | 1,560,576 B | 2,631,680 B | 2,648,064 B |
| Idle | x64 | 1,323,008 B | 1,316,864 B | 2,437,120 B | 2,428,928 B |
| Active | x64 | 1,323,008 B | 1,316,864 B | 2,461,696 B | 2,478,080 B |

The final 20-run v1.0.1 comparison measured Lite's private working-set median
at 434,176 B on x86 (4 KB lower than v1.0.0) and 401,408 B on x64 (unchanged).
These readings are about 0.41 MB and 0.38 MB, below the 0.6 MB figure. Total
working-set medians were equal on x86 and one 4 KB page lower on x64. Individual
high-water readings varied on both builds; the x86 v1.0.1 maximum was 8 KB
higher for private working set, while x64 did not exceed v1.0.0. Full remains
byte-for-byte unchanged. The experimental Full working-set trim saved resident
memory but caused extra first-click page
faults; deferring the optional tray library saved less memory and delayed the
first tray action. Both were left out to preserve runtime behavior. See
`BASELINE.md` for measurements and rejected experiments.

## Privacy and security

KeepScreenOn makes no network requests and writes no settings. Full uses named synchronization objects for its CLI owner and cancellation, and Lite/Full GUI windows use a session-local mutex while one shared GUI request is active. Window messages update other open GUI instances without a worker thread or periodic status polling. Process monitoring takes a snapshot and opens synchronization handles to matching processes; it does not read process memory or inspect files. The app does not request elevation or modify a power plan.

For security reports, see [SECURITY.md](SECURITY.md). Please include the exact executable, OS version, architecture, and reproduction steps.

## Troubleshooting and FAQ

**The display still sleeps.** Confirm Full is not in System only mode or paused while on battery. Legacy systems without `SetThreadExecutionState` have only the screen-saver fallback. The API does not override a user-requested sleep.

**The screen saver appears.** `SetThreadExecutionState` does not suppress the screen saver. On older systems, the fallback disables the screen-saver active setting while the app runs and attempts to restore it at normal close.

**A process name is not found.** Use the exact executable filename, including `.exe`, with no directory path. The app binds processes present in its startup snapshot; later launches are outside that request.

**Can I run two CLI requests?** No. Full permits one persistent CLI request so `--off` has an unambiguous owner. Lite and Full GUI windows share one GUI request across the current Windows session.

**Does Windows 95 work?** The x86 image is configured as a legacy PE candidate and uses ANSI APIs, but the application has not been run in Windows 95. It is not claimed as verified Windows 95 software.

## Contributing

Keep application code in the small source modules under `src/` and preserve the single-translation-unit optimized build. Maintain the native Win32 and no-runtime-dependency design. Run the CMake build and checks, and state exactly which OS and power behavior you tested. See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

MIT. See [LICENSE](LICENSE).
