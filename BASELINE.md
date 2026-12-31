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

The comparison in this section documents the first source refinement and is
kept as historical evidence. The final shared-source candidates and the latest
matched comparison are recorded below.

The CMake release preset builds both architectures with Clang 23.0.0, LLD 23.0.0, and the installed Windows SDK. It uses `/Brepro`; two consecutive runs produced identical hashes.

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

## Final dual-edition candidate and initial five-trial Lite comparison

The final local candidate set was built on the same Windows 11 x64 host from
the current source using Clang 23.0.0git, LLD 23.0.0, and Windows SDK
10.0.26100.0. The current Lite build omits the icon resource and does not call
`LoadIconA`; Full includes the custom resource and tray icon. This brought Lite
back to the original's measured GDI count. The Lite screenshots use the OS
default window icon.

`tests/Measure-Lite.ps1` interleaved five runs of each Original, Lite, and
Lite-untrimmed x86/x64 binary. Each run started minimized, settled two
seconds, sampled twice one second apart in idle and active states, checked
On/Off status, then closed normally. Table entries show the median of the
five trial-level medians and the min–max range. CPU is normalized to logical
processors. Raw samples and paired results are in the generated
`build/memory-final3/lite-measurements.json` report.

### x86 measurements

| Metric | Original idle | Lite idle | Original active | Lite active |
|---|---:|---:|---:|---:|
| Private bytes | 1,470,464 [1,462,272–1,540,096] | 1,466,368 [1,454,080–1,540,096] | 1,470,464 [1,462,272–1,540,096] | 1,466,368 [1,454,080–1,540,096] |
| Working set | 2,596,864 [2,592,768–2,625,536] | 2,592,768 [2,584,576–2,613,248] | 2,625,536 [2,621,440–2,654,208] | 2,621,440 [2,613,248–2,641,920] |
| Peak private | 1,495,040 [1,490,944–1,568,768] | 1,495,040 [1,462,272–1,572,864] | 1,495,040 [1,490,944–1,568,768] | 1,495,040 [1,462,272–1,572,864] |
| Peak working set | 8,368,128 [8,351,744–8,413,184] | 8,364,032 [8,355,840–8,413,184] | 8,368,128 [8,351,744–8,413,184] | 8,364,032 [8,355,840–8,413,184] |
| CPU percent | 0 [0–0] | 0 [0–0] | 0 [0–0] | 0 [0–0] |
| Threads | 3 [3–4] | 3 [3–4] | 3 [3–4] | 3 [3–4] |
| Handles | 102 [102–102] | 102 [102–102] | 102 [102–102] | 102 [102–102] |
| GDI objects | 6 [6–6] | 6 [6–6] | 6 [6–6] | 6 [6–6] |
| USER objects | 4 [4–4] | 3 [3–3] | 4 [4–4] | 3 [3–3] |

### x64 measurements

| Metric | Original idle | Lite idle | Original active | Lite active |
|---|---:|---:|---:|---:|
| Private bytes | 1,269,760 [1,261,568–1,282,048] | 1,269,760 [1,265,664–1,290,240] | 1,269,760 [1,261,568–1,282,048] | 1,269,760 [1,265,664–1,290,240] |
| Working set | 2,437,120 [2,433,024–2,437,120] | 2,428,928 [2,424,832–2,433,024] | 2,461,696 [2,457,600–2,461,696] | 2,449,408 [2,445,312–2,453,504] |
| Peak private | 1,298,432 [1,290,240–1,310,720] | 1,298,432 [1,290,240–1,318,912] | 1,298,432 [1,290,240–1,310,720] | 1,298,432 [1,290,240–1,318,912] |
| Peak working set | 7,569,408 [7,548,928–7,581,696] | 7,548,928 [7,540,736–7,557,120] | 7,569,408 [7,548,928–7,581,696] | 7,548,928 [7,540,736–7,557,120] |
| CPU percent | 0 [0–0] | 0 [0–0] | 0 [0–0] | 0 [0–0] |
| Threads | 3 [3–4] | 3 [3–4] | 3 [3–4] | 3 [3–4] |
| Handles | 85 [85–85] | 85 [85–85] | 85 [85–85] | 85 [85–85] |
| GDI objects | 6 [6–6] | 6 [6–6] | 6 [6–6] | 6 [6–6] |
| USER objects | 4 [4–4] | 3 [3–3] | 4 [4–4] | 3 [3–3] |

### Working-set trim trade-off and ceiling status

| Architecture / state | Trimmed Lite working set | Untrimmed Lite working set |
|---|---:|---:|
| x86 idle | 2,592,768 [2,584,576–2,613,248] B | 8,646,656 [8,622,080–8,654,848] B |
| x86 active | 2,621,440 [2,613,248–2,641,920] B | 8,654,848 [8,630,272–8,663,040] B |
| x64 idle | 2,428,928 [2,424,832–2,433,024] B | 7,892,992 [7,884,800–7,905,280] B |
| x64 active | 2,449,408 [2,445,312–2,453,504] B | 7,901,184 [7,892,992–7,913,472] B |

The trim lowers steady resident working set by about 6.0 MiB on x86 and 5.5 MiB
on x64 in this host comparison. Private-byte ranges overlap substantially
between trimmed and untrimmed builds, so the trim is not a committed-memory
optimization. CPU samples were 0% at this resolution for both variants.

The strict ceiling still does **not** pass. The x64 Lite private-byte maximum
exceeded the original observed maximum by 8 KiB; peak-private exceeded it by
8 KiB on x64 and 4 KiB on x86. Peak working-set maximum did not exceed the
original range, and the medians were at or below the original medians. Raw
paired data shows the x64 private/peak-private difference concentrated in two
trials; those observations are retained, not discarded. The remaining small
private-counter differences need further investigation before marking the
memory requirement verified.

## Pre-sync local binary provenance (superseded)

These files remain local build candidates in `build/release/`; they are not a
published release. `build/release/pe-validation.json` records the checked PE
fields, imports, sections, sizes, and hashes.

| Artifact | Size | SHA-256 | PE details |
|---|---:|---|---|
| KeepScreenOn-Lite-x86.exe | 4,608 B | `0F9684557CD06F2CE86E40A3B9A0B7C3BC5514F3B27494C07DED5D53926BA270` | PE32, i386, GUI, OS/subsystem 4.0, 8 KiB stack |
| KeepScreenOn-Lite-x64.exe | 5,632 B | `54D985D1EB3E0CADA3C9ED337C2976EB7FBC595E094467079A5C0924FFB5A060` | PE32+, AMD64, GUI, OS/subsystem 5.2, 8 KiB stack |
| KeepScreenOn-Full-x86.exe | 20,480 B | `B2CFA8516B5482DE8D4CD55412E05225EA2EEA5F7D0656B8F68A4C852B9D3D30` | PE32, i386, GUI, OS/subsystem 4.0, 64 KiB stack |
| KeepScreenOn-Full-x64.exe | 23,040 B | `4DB302CA4E10ECFA25EB82FF97FFC4A507D63AA82C9EB017ADFBC0EE1F532DB1` | PE32+, AMD64, GUI, OS/subsystem 5.2, 64 KiB stack |

## Expanded ten-trial matched Lite comparison

The five-trial report above is retained as an earlier snapshot. A larger
interleaved run measured ten trials of Original, trimmed Lite, and untrimmed
Lite for each architecture using the same state sequence and sample method.
The current release Lite hashes are unchanged from the prior five-trial run.
Raw samples and per-trial comparisons are in
`build/memory-final4/lite-measurements.json`.

Entries below show the median of ten trial-level medians and the observed
minimum–maximum range. CPU was sampled for one second and normalized by
logical processor count. Thread and object values are process observations
from the same host.

### x86

| Metric | Original idle | Lite idle | Original active | Lite active |
|---|---:|---:|---:|---:|
| Private bytes | 1,568,768 [1,482,752–1,581,056] B | 1,562,624 [1,482,752–1,568,768] B | 1,568,768 [1,482,752–1,581,056] B | 1,562,624 [1,482,752–1,568,768] B |
| Working set | 2,603,008 [2,596,864–2,609,152] B | 2,592,768 [2,588,672–2,678,784] B | 2,631,680 [2,625,536–2,637,824] B | 2,621,440 [2,617,344–2,707,456] B |
| Peak private | 1,568,768 [1,482,752–1,581,056] B | 1,562,624 [1,482,752–1,568,768] B | 1,568,768 [1,482,752–1,581,056] B | 1,562,624 [1,482,752–1,568,768] B |
| Peak working set | 8,382,464 [8,347,648–8,413,184] B | 8,400,896 [8,372,224–8,425,472] B | 8,382,464 [8,347,648–8,413,184] B | 8,400,896 [8,372,224–8,425,472] B |
| CPU percent | 0 [0–0] | 0 [0–0] | 0 [0–0] | 0 [0–0] |
| Threads | 4 [3–4] | 4 [3–4] | 4 [3–4] | 4 [3–4] |
| Handles | 102 [102–102] | 102 [102–102] | 102 [102–102] | 102 [102–102] |
| GDI objects | 6 [6–6] | 6 [6–6] | 6 [6–6] | 6 [6–6] |
| USER objects | 4 [4–4] | 3 [3–3] | 4 [4–4] | 3 [3–3] |

### x64

| Metric | Original idle | Lite idle | Original active | Lite active |
|---|---:|---:|---:|---:|
| Private bytes | 1,302,528 [1,286,144–1,327,104] B | 1,314,816 [1,286,144–1,318,912] B | 1,302,528 [1,286,144–1,327,104] B | 1,314,816 [1,286,144–1,318,912] B |
| Working set | 2,422,784 [2,408,448–2,437,120] B | 2,412,544 [2,408,448–2,428,928] B | 2,447,360 [2,433,024–2,461,696] B | 2,433,024 [2,428,928–2,449,408] B |
| Peak private | 1,302,528 [1,286,144–1,327,104] B | 1,314,816 [1,286,144–1,318,912] B | 1,302,528 [1,286,144–1,327,104] B | 1,314,816 [1,286,144–1,318,912] B |
| Peak working set | 7,557,120 [7,536,640–7,585,792] B | 7,544,832 [7,532,544–7,557,120] B | 7,557,120 [7,536,640–7,585,792] B | 7,544,832 [7,532,544–7,557,120] B |
| CPU percent | 0 [0–0] | 0 [0–0] | 0 [0–0] | 0 [0–0] |
| Threads | 3 [3–4] | 4 [3–4] | 3 [3–4] | 4 [3–4] |
| Handles | 85 [85–85] | 85 [85–85] | 85 [85–85] | 85 [85–85] |
| GDI objects | 6 [6–6] | 6 [6–6] | 6 [6–6] | 6 [6–6] |
| USER objects | 4 [4–4] | 3 [3–3] | 4 [4–4] | 3 [3–3] |

### Trim trade-off and remaining ceiling result

| Architecture / state | Trimmed Lite working set | Untrimmed Lite working set |
|---|---:|---:|
| x86 idle | 2,592,768 [2,588,672–2,678,784] B | 8,743,936 [8,675,328–8,753,152] B |
| x86 active | 2,621,440 [2,617,344–2,707,456] B | 8,753,152 [8,683,520–8,761,344] B |
| x64 idle | 2,412,544 [2,408,448–2,428,928] B | 7,962,624 [7,946,240–7,987,200] B |
| x64 active | 2,433,024 [2,428,928–2,449,408] B | 7,970,816 [7,954,432–7,995,392] B |

The one-time trim lowers the observed working-set median by about 5.9 MiB on
x86 and 5.3 MiB on x64. Private-byte ranges overlap; the trim is not a
committed-memory optimization. The application creates no worker thread. Both
Original and Lite thread counts ranged from 3 to 4 in each architecture; the
ten-trial x64 median was 3 for Original and 4 for Lite.

The strict ceiling remains unverified. Private-byte maxima were within the
Original maximum on both architectures. The x86 Lite working-set maximum was
69,632 bytes above the Original maximum, and its peak-working-set maximum was
12,288 bytes above. The working-set excess came from trial 8: Lite's x86
private bytes were 36 KiB below Original while its working set was 76 KiB
higher, so this was resident-set variation rather than a private-byte rise.
The x64 private-byte median was 12 KiB higher for Lite, but its maximum stayed
8 KiB below Original's maximum. These outliers remain in the report; further
controlled runs or a stable environment are needed before claiming the hard
ceiling passes.

## Shared-GUI candidate measurement and binary sizes

After centering the Lite status and credit, adding message-driven shared GUI
state, and switching to Clang `-Oz`, `tests/Measure-Lite.ps1` ran another ten
interleaved trials of Original, current Lite, and current Lite without the
working-set trim. Raw results are in
`build/memory-final5/lite-measurements.json`. The method and host match the
prior comparisons. CPU was sampled for one second and normalized by logical
processor count.

### x86 Lite

| Metric | Original idle | Lite idle | Original active | Lite active |
|---|---:|---:|---:|---:|
| Private bytes | 1,568,768 [1,466,368–1,576,960] B | 1,560,576 [1,495,040–1,572,864] B | 1,568,768 [1,466,368–1,576,960] B | 1,560,576 [1,495,040–1,572,864] B |
| Working set | 2,603,008 [2,596,864–2,699,264] B | 2,598,912 [2,588,672–2,605,056] B | 2,631,680 [2,625,536–2,727,936] B | 2,648,064 [2,637,824–2,654,208] B |
| Peak private | 1,568,768 [1,495,040–1,576,960] B | 1,560,576 [1,495,040–1,572,864] B | 1,568,768 [1,495,040–1,576,960] B | 1,560,576 [1,495,040–1,572,864] B |
| Peak working set | 8,400,896 [8,364,032–8,413,184] B | 8,425,472 [8,392,704–8,450,048] B | 8,400,896 [8,364,032–8,413,184] B | 8,425,472 [8,392,704–8,450,048] B |
| CPU percent | 0 [0–0] | 0 [0–0] | 0 [0–0] | 0 [0–0] |

### x64 Lite

| Metric | Original idle | Lite idle | Original active | Lite active |
|---|---:|---:|---:|---:|
| Private bytes | 1,323,008 [1,265,664–1,335,296] B | 1,316,864 [1,286,144–1,323,008] B | 1,323,008 [1,265,664–1,335,296] B | 1,316,864 [1,286,144–1,323,008] B |
| Working set | 2,437,120 [2,428,928–2,445,312] B | 2,428,928 [2,424,832–2,433,024] B | 2,461,696 [2,453,504–2,469,888] B | 2,478,080 [2,473,984–2,486,272] B |
| Peak private | 1,323,008 [1,294,336–1,335,296] B | 1,316,864 [1,286,144–1,323,008] B | 1,323,008 [1,294,336–1,335,296] B | 1,316,864 [1,286,144–1,323,008] B |
| Peak working set | 7,589,888 [7,565,312–7,602,176] B | 7,579,648 [7,565,312–7,602,176] B | 7,589,888 [7,565,312–7,602,176] B | 7,579,648 [7,565,312–7,602,176] B |
| CPU percent | 0 [0–0] | 0 [0–0] | 0 [0–0] | 0 [0–0] |

The current private-byte maxima stayed within Original on both architectures.
The x86 Lite peak-working-set maximum was 36,864 B above Original. The x64
active working-set maximum was 16,384 B above Original; the x86 ordinary
working-set maximum stayed within Original's range, which includes a high
Original trial. These remaining range differences keep the strict memory
ceiling unverified. Current Lite had 0% sampled CPU in idle and active states,
three to four threads, and one extra handle while active for the shared GUI
mutex. Idle handle counts matched Original. GDI and USER counts matched the
ten-trial Original observations.

The one-time trim lowered current Lite working-set medians against the
untrimmed build by about 5.8 MiB on x86 and 5.2 MiB on x64 in idle and active
states. Private-byte ranges overlapped. The trim reduces resident working set;
it does not reduce committed/private bytes. The message-driven synchronization
adds no worker thread or polling timer.

The final four-target build is reproducible with Clang `-Oz`. It is 512 B
smaller per Full architecture than the otherwise equivalent `/O1` build. The
Lite sizes are 5,632 B for x86 and 6,656 B for x64 with the working-set trim
enabled. These are the v1.0.0 artifact hashes:

| Artifact | Size | SHA-256 |
|---|---:|---|
| KeepScreenOn-Lite-x86.exe | 5,632 B | `04101221C8A9BDA04000343BB4ACAD8CB2A95F2E488B7F2FA598669E91FC44B1` |
| KeepScreenOn-Lite-x64.exe | 6,656 B | `95256B6DB1B54A7BA47E192F004E1010521E22A68EAF385AACCFF641E0FA17DF` |
| KeepScreenOn-Full-x86.exe | 20,992 B | `2C1D9249852A16B54C8413480F5515BBBD908AD47932F6242C5317A972CCB549` |
| KeepScreenOn-Full-x64.exe | 23,552 B | `2DF079604D8CAA88B364CBC3E3C12B82DC22CABE8554882B61EFB06882547F69` |

## v1.0.1 visual and memory checks

Lite adds `SS_CENTERIMAGE` to the existing status and credit static controls.
After the main window is shown, startup invalidates and synchronously paints
the existing credit control once so it appears in the first frame. This adds
no child window, allocation, timer, thread, or background work. Smoke checks
verify the credit text and visibility at startup, Off, On, and after minimizing
and restoring the window. Five consecutive Lite screenshot runs also showed
the credit in the Off capture every time.

Memory was measured on the same Windows 11 host with the v1.0.0 release
binaries and the final v1.0.1 binaries in twenty alternating launches per architecture.
Each app was minimized and sampled after a two-second settle. Private working
set was counted from `QueryWorkingSet` entries with the Shared bit clear.

| Architecture | Metric | v1.0.0 median [min–max] | v1.0.1 median [min–max] |
|---|---|---:|---:|
| x86 | Private bytes | 1,531,904 [1,355,776–1,544,192] B | 1,529,856 [1,351,680–1,544,192] B |
| x86 | Working set | 2,596,864 [2,580,480–2,883,584] B | 2,596,864 [2,584,576–2,899,968] B |
| x86 | Private working set | 438,272 [425,984–524,288] B | 434,176 [430,080–532,480] B |
| x64 | Private bytes | 1,286,144 [1,245,184–1,298,432] B | 1,286,144 [1,249,280–1,302,528] B |
| x64 | Working set | 2,433,024 [2,420,736–2,502,656] B | 2,428,928 [2,416,640–2,494,464] B |
| x64 | Private working set | 401,408 [401,408–425,984] B | 401,408 [397,312–425,984] B |

The private working-set median fell by 4 KB on x86 and stayed level on x64:
about 0.41 MB and 0.38 MB, both below the 0.6 MB reading. Total working-set
medians were equal on x86 and one 4 KB page lower on x64. High-water readings
varied on both versions; the x86 v1.0.1 maximum was 16 KB higher for total
working set and 8 KB higher for private working set, while the x64 maxima did
not exceed v1.0.0. The overlapping ranges and unchanged medians show no
repeatable increase, but do not support a claim that every individual peak is
lower. Full remains byte-for-byte identical to v1.0.0.

### Memory experiments not included

Enabling the one-time working-set trim in Full lowered its current total
working set by about 5.6–6.0 MiB. The first Full click then counted 170–200
page faults on x86 versus 4–5 without trim, and 166–219 on x64 versus 7–11.
Median activation
latency stayed near 15 ms, but the extra first-use work breaks the no-runtime-
effect requirement, so the change was discarded.

Deferring the optional `shell32.dll` load until the tray checkbox is enabled
lowered Full's idle working set by about 0.85 MB x86 and 0.64 MB x64, and its
private working set by about 90 KB on each architecture. The first tray action
then measured about 1.6 ms slower x86 and 2.3 ms slower x64 and incurred more
page faults. The tray host rejected icon registration on this machine, so its
visible behavior could not be verified here. That change was discarded.

Calling `HeapCompact` once after window creation showed no repeatable decrease
beyond one or two 4 KB pages and was removed. No further memory reduction was
kept because the remaining candidates changed first-use runtime work or had
no measurable benefit.

The final sizes remain 5,632 B Lite x86, 6,656 B Lite x64, 20,992 B Full x86,
and 23,552 B Full x64. The v1.0.1 artifact hashes are:

| Artifact | Size | SHA-256 |
|---|---:|---|
| KeepScreenOn-Lite-x86.exe | 5,632 B | `98D643E2A243BD6A54F825A5CA8E35FBCC5312BCAB3DB82888CC460AAF23363A` |
| KeepScreenOn-Lite-x64.exe | 6,656 B | `299D74E13A269F629B6BEB4D393344FA2729489E5455013154756FA697B359E8` |
| KeepScreenOn-Full-x86.exe | 20,992 B | `2C1D9249852A16B54C8413480F5515BBBD908AD47932F6242C5317A972CCB549` |
| KeepScreenOn-Full-x64.exe | 23,552 B | `2DF079604D8CAA88B364CBC3E3C12B82DC22CABE8554882B61EFB06882547F69` |

For v1.0.1, the Windows CMake CI preset passed PE validation, Clang static
analysis, the GUI/CLI smoke suite, and restore retry (4/4).

## v1.0.2 full audit

The v1.0.2 audit changed only Full tray behavior and test coverage. Lite x86 and
x64 are byte-for-byte identical to v1.0.1. Full's menu now reports a remote
request as active, offers **Turn Off**, and disables Mode and Duration while a
different instance owns the request. If the tray API is unavailable, Full
clears the checkbox and explains the failure. These code paths run on tray
interaction; Lite's idle and active paths are unchanged.

| Artifact | Size | SHA-256 |
|---|---:|---|
| KeepScreenOn-Lite-x86.exe | 5,632 B | `98D643E2A243BD6A54F825A5CA8E35FBCC5312BCAB3DB82888CC460AAF23363A` |
| KeepScreenOn-Lite-x64.exe | 6,656 B | `299D74E13A269F629B6BEB4D393344FA2729489E5455013154756FA697B359E8` |
| KeepScreenOn-Full-x86.exe | 20,992 B | `26FDEB5E9036BDE40F56749A943E141D38FFA8F5AF8FB417E19142FD7A1D3B48` |
| KeepScreenOn-Full-x64.exe | 23,552 B | `97815FF4589F501E7362F17CFF98466C7F340D3C6C7992BE2F72D4E1D2C69E74` |

`ctest --preset windows-ci --parallel 1` passed 6/6 tests in 93.16 seconds:
PE validation, Clang static analysis, Windows GUI/CLI smoke, restore retry,
tray unavailable, and remote tray menu state. The smoke test exercised Lite,
Full, x86, and x64 together, checking that each owner updates all four windows
and that another window can toggle the request off. The legacy ABI checks passed
for x86 and x64, and portable ZIP round trips preserved all four executable
hashes.

The host did not provide a usable tray icon, so icon registration and the real
context popup could not be exercised end to end. The tray failure branch was
tested with an isolated test build; menu labels and configuration availability
were checked for Off, local-owner, and remote-owner states. Physical display or
sleep behavior, physical AC transitions, and legacy Windows runtime behavior
remain unverified.
