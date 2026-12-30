# Original implementation baseline

This record captures the repository before the first implementation changes. The source snapshot is preserved in Git history at commit `e7411d1` and earlier source commits.

## Environment and procedure

- Host OS reported by .NET: `Microsoft Windows NT 10.0.26300.0`.
- Host architecture: 64-bit Windows.
- Measurement date: 2026-12-30 (local host time, UTC+08:00).
- Three sequential runs were made for each executable.
- Each process started minimized, settled for two seconds, then had two idle samples taken one second apart. The native button was clicked, the status text was checked, and two activated samples were taken one second apart. The app was deactivated and closed normally.
- Idle CPU was measured over the idle interval and normalized by the host logical processor count. The host reported 0% at the measurement resolution in all six runs.
- Private bytes, working set, peak counters, thread count, and handle count came from Windows process counters. GDI and USER counts came from `GetGuiResources`.
- The UI transition to `Status: On` and back to `Status: Off` was verified. The host was not left awake long enough to verify actual sleep/display behavior.

The executable files present in the workspace are ignored by Git, so their original compiler provenance is unknown. These results are a useful local benchmark, not a reproducible release benchmark.

## Existing workspace executables

| Artifact | Size | SHA-256 | PE details |
| --- | ---: | --- | --- |
| `KeepScreenOn32.exe` | 5,120 bytes | `FB533C2892A495A38B98D21D8CC3A9D8AB1462B0A0A80589F6D93206587AD1F7` | PE32 / i386 / GUI / subsystem 6.0 |
| `KeepScreenOn64.exe` | 13,734 bytes | `4E52F46577DE8A016FB2E039DECFB39411E46A6B046412CB77871CF852991AE7` | PE32+ / x86-64 / GUI / subsystem 5.2 |

The checked-out x86 executable does not meet the stated Windows 95 target: its PE subsystem version is 6.0, and it also has modern image flags. The x64 executable cannot target Windows 95. Both files import only `KERNEL32.dll` and `USER32.dll`; `SetThreadExecutionState` is resolved dynamically. The existing x86 executable reserves a 1 MiB stack, while the x64 executable reserves 8 KiB.

## Runtime measurements

Values below are the minimum and maximum of the three trial-level medians. Idle and activated values were sampled separately. Windows reported three or four threads for x86 and four for x64; the source itself creates no worker threads. Treat these process counters as observations of this host and binary, not as a source-level thread guarantee.

| Metric | x86 idle | x86 activated | x64 idle | x64 activated |
| --- | ---: | ---: | ---: | ---: |
| Private bytes | 1,368,064–1,437,696 B | 1,368,064–1,437,696 B | 1,175,552–1,183,744 B | 1,175,552–1,183,744 B |
| Working set | 2,646,016–2,650,112 B | 2,723,840–2,736,128 B | 2,560,000–2,568,192 B | 2,637,824–2,650,112 B |
| Peak private counter | 1,368,064–1,437,696 B | 1,368,064–1,437,696 B | 1,175,552–1,183,744 B | 1,175,552–1,183,744 B |
| Peak working set | 7,417,856–7,450,624 B | 7,417,856–7,450,624 B | 6,508,544–6,516,736 B | 6,508,544–6,516,736 B |
| Idle CPU | 0% observed | — | 0% observed | — |
| Threads | 3–4 | 3–4 | 4 | 4 |
| Handles | 99 | 99 | 82 | 82 |
| GDI objects | 2 | 2 | 2 | 2 |
| USER objects | 4 | 4 | 4 | 4 |

The original source calls `SetProcessWorkingSetSize` once after showing the window. The working-set results above include that trim. An untrimmed candidate build was also measured: its x64 working set was 7,159,808–7,786,496 bytes, versus 2,560,000–2,568,192 bytes for the baseline, while private bytes remained near baseline. The single inherited call was retained to meet the explicit working-set ceiling. It is not repeated, and private bytes and executable size remain separate measurements because trimming resident pages does not reduce committed memory.

## Source build check

The original source built with MSYS2 MinGW-w64 GCC 16.2.0 for x64 at 13,734 bytes. That fresh build had SHA-256 `E43E72A4512C6F334B32BAC02A564437E33BEC1E284ABACDD9DDB517A1A062D6`; its hash differs from the same-sized workspace executable.

The installed i686 MinGW-w64 GCC 16.2.0 identifies as `i686-w64-mingw32`, but both compilation and linking exited with status 1 and emitted no diagnostic in this environment. No fresh x86 baseline was produced. The existing x86 executable was used for the runtime measurements above.

## First source refinement: reproducible Lite candidates

`build.ps1` builds both architectures with Clang 23.0.0, LLD 23.0.0, and the installed Windows SDK. It uses `/Brepro`; two consecutive runs produced identical hashes.

| Artifact | Size | SHA-256 | PE details |
| --- | ---: | --- | --- |
| `build/lite/KeepScreenOn-Lite-x86.exe` | 4,096 bytes | `5DBEFEE195E0DFBC96717D0D70F4E5CB7FEBF28376D978886090AE9979E54554` | PE32 / i386 / GUI / OS and subsystem 4.0 / 8 KiB stack reserve |
| `build/lite/KeepScreenOn-Lite-x64.exe` | 5,120 bytes | `67F85B6D214F2D76170B69BFC7BF4594B7040F47D6026014ECB0053A651F80BF` | PE32+ / x86-64 / GUI / subsystem 5.2 / 8 KiB stack reserve |

Both images have no CRT import. Their static imports are limited to `KERNEL32.dll` and `USER32.dll`. `SetThreadExecutionState` and `SetProcessWorkingSetSize` are resolved dynamically. The x86 compiler targets i386 instructions. These checks do not replace a Windows 95 runtime test.

Six x86 and six x64 runs on the Windows 11 host verified On/Off status transitions and normal window closure. Resource counters varied materially in a few runs, including while idle: the x86 process reached 108 handles and 6 GDI objects in one run; an x64 idle working-set sample ranged up to 3,366,912 bytes. One x86 trial measured 0.05% idle CPU at the sample resolution; the other sampled intervals reported 0%. These outliers are retained below rather than discarded.

| Metric | Original x86 baseline | Current x86 candidate observations | Original x64 baseline | Current x64 candidate observations |
| --- | ---: | ---: | ---: | ---: |
| Idle private bytes | 1,433,600–1,441,792 B | 1,355,776–1,560,576 B | 1,175,552–1,183,744 B | 1,155,072–1,228,800 B |
| Activated private bytes | 1,433,600–1,441,792 B | 1,355,776–1,560,576 B | 1,175,552–1,183,744 B | 1,155,072–1,228,800 B |
| Idle working set | 2,650,112–2,662,400 B | 2,646,016–4,190,208 B | 2,555,904–2,560,000 B | 2,551,808–3,366,912 B |
| Activated working set | 2,736,128–2,752,512 B | 2,732,032–4,218,880 B | 2,637,824–2,641,920 B | 2,629,632–3,428,352 B |
| Peak private counter | 1,433,600–1,441,792 B | 1,355,776–1,560,576 B | 1,175,552–1,183,744 B | 1,155,072–1,228,800 B |
| Peak working set | 7,446,528 B | 7,417,856–7,917,568 B | 6,516,736–6,520,832 B | 6,483,968–7,135,232 B |

The refined candidate's private-byte and working-set ranges include noisy runs and exceed the original ranges in several metrics. The strict Lite memory ceiling is not established. The x64 sample ranges were within baseline in the earlier controlled comparison, but the broader repeat set above prevents treating that as a release pass. More controlled repeated measurements are required. These tests exercise the modern Windows API path only; they do not establish Windows 95 power behavior or a Full edition footprint.

## Compatibility findings

- Microsoft documents `SetThreadExecutionState` for Windows XP and later. Its contract does not prevent a user from manually sleeping the system and does not stop the screen saver.
- The baseline source's older-OS fallback used several `SystemParametersInfo` settings. It did not check API return values and treated unavailable low-power and power-off options as successful. The measured host did not exercise this fallback. The first source change narrows it to the screen-saver active setting and checks its return values.
- The fallback changes a system screen-saver setting while active. Abrupt termination can bypass normal restoration.
- Windows 95 compatibility, legacy power behavior, modern display sleep behavior, and Windows 98/ME/NT 4.0 compatibility have not been runtime-tested.

These findings are the starting point for the Lite memory ceiling. They do not establish that the current binaries satisfy that ceiling on other Windows versions or hardware.
