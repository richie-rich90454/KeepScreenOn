# Compatibility and verification

This report separates PE inspection, API documentation, host smoke tests, and
actual operating-system behavior. The x86 image is deliberately built as a
PE32/i386 GUI executable with OS and subsystem version 4.0. That is evidence of
the requested image target, not evidence that it runs on Windows 95.

## Image inspection

The four local candidates are built from `KeepScreenOn.c` with Clang 23.0.0git,
LLD 23.0.0, and Windows SDK 10.0.26100.0. `build/release/pe-validation.json`
records their PE headers, static imports, sections, sizes, and SHA-256 values.
The build uses `/nodefaultlib`; the verifier rejects CRT and managed-runtime
imports and checks each file's GUI entry point. Full has the custom icon as a
native resource; Lite omits the resource and icon load at compile time.

| Image | Format | PE machine | OS/subsystem version | Instructions | Stack reserve |
|---|---|---|---:|---|---:|
| Lite x86 | PE32 | i386 | 4.0 | i386 target | 8 KiB |
| Full x86 | PE32 | i386 | 4.0 | i386 target | 64 KiB |
| Lite x64 | PE32+ | AMD64 | 5.2 | x64 target | 8 KiB |
| Full x64 | PE32+ | AMD64 | 5.2 | x64 target | 64 KiB |

Every candidate has static imports from `KERNEL32.dll` and `USER32.dll` only.
Full resolves optional functions at runtime; Lite does not retain the Full
process, CLI, tray, or icon code. Lite's measured GDI-object count matches the
original baseline; no causal Lite-versus-Full resource comparison is claimed.
The exact import lists and edition-string checks are in the generated PE
report. Full's icon is a native resource and adds no separate runtime
dependency.

## API behavior and version evidence

Microsoft's current API pages give minimum supported clients. Those tables do
not rule out earlier historical exports, but this project does not treat an
unverified historical export as a tested guarantee.

| API or behavior | Documented minimum / notes | Project handling |
|---|---|---|
| `SetThreadExecutionState` | Windows XP; does not block a user's explicit sleep action or stop the screen saver | Resolved dynamically. On success, display and system flags are continuous until cleared. |
| `GetSystemPowerStatus` and `PBT_APMPOWERSTATUSCHANGE` | Windows XP | Resolved/handled dynamically. AC-only activation is rejected if power status is unavailable or unknown. |
| `CreateToolhelp32Snapshot`, `Process32First`, `Process32Next` | Windows XP in current Microsoft API references | Resolved dynamically. Process-name matching takes one snapshot and opens handles to matches. |
| `GetModuleBaseNameA` (PSAPI) | Windows XP | Dynamically loaded fallback for process image-name verification when the Vista API is absent. |
| `QueryFullProcessImageNameA` | Windows Vista | Resolved dynamically and preferred for process image-name verification. |
| `Shell_NotifyIconA` | Current API requirements say XP; documentation also describes pre-version-5 Shell behavior on Windows 95/98/NT 4.0 | Loaded only by the Full GUI. The code uses `NOTIFYICONDATAA_V1_SIZE`; older-shell tray operation still needs runtime testing. |
| `SystemParametersInfoA` screen-saver settings | Current function reference describes the screen-saver active actions; historical support is not established here by a runtime test | Statically imported for the legacy fallback. It saves/restores only the screen-saver active setting. |

The fallback is not equivalent to an execution-state request. It does not
prevent system sleep or power-off and can leave the system setting changed if
the process is forcibly terminated. A normal close and explicit deactivation
attempt to restore the saved value and report a failure.

## Operating-system matrix

| OS | Image/API evidence | Runtime status |
|---|---|---|
| Windows 95 | x86 PE32/i386, PE OS/subsystem 4.0. Baseline imports are limited to KERNEL32/USER32. The screen-saver fallback and pre-v5 tray behavior are historical paths. | **Not tested.** No Windows 95 VM/emulator or suitable hardware is available in this environment. |
| Windows 98 / 98 SE / ME | x86 target and dynamic lookup allow optional API absence to be handled without an unsupported static import. | **Not tested.** Legacy fallback and process/tray behavior remain unverified. |
| Windows NT 4.0 | x86 image target is inspected; optional APIs are not statically imported. | **Not tested.** |
| Windows 2000 | Current documentation lists the execution-state, power-status, process-snapshot and PSAPI functions used here as XP minimum. | **Not tested.** The limited fallback is the only claimed power path when execution-state APIs are absent. |
| Windows XP | Current documentation lists `SetThreadExecutionState`, power status, process snapshots, PSAPI basename lookup, and the power-status broadcast at XP or later. | **Not tested.** |
| Windows Vista | XP APIs above plus `QueryFullProcessImageNameA`. | **Not tested.** |
| Windows 7 / 8 / 8.1 / 10 | API documentation supports the dynamically resolved paths used by the application. | **Not tested on these individual versions.** |
| Windows 11 x64 | Four binaries launched; GUI toggles, controls, CLI process/timing flows, and tray enable/disable passed the local smoke suite. | **Tested for application behavior.** Actual sleep/display timeout and physical AC transition behavior were not observed. |

The Windows 11 tests exercise real application processes and API return paths,
but they do not prove that the monitor blanks or the computer sleeps after a
particular timeout. They also do not exercise the legacy fallback.

## References

- [SetThreadExecutionState](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setthreadexecutionstate)
- [GetSystemPowerStatus](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getsystempowerstatus)
- [PBT_APMPOWERSTATUSCHANGE](https://learn.microsoft.com/en-us/windows/win32/power/pbt-apmpowerstatuschange)
- [CreateToolhelp32Snapshot](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-createtoolhelp32snapshot)
- [Process32First](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-process32first)
- [QueryFullProcessImageNameA](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-queryfullprocessimagenamea)
- [GetModuleBaseNameA](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getmodulebasenamea)
- [Shell_NotifyIconA](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shell_notifyicona)
- [NOTIFYICONDATAA version sizing](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-notifyicona)
- [SystemParametersInfoA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-systemparametersinfoa)
