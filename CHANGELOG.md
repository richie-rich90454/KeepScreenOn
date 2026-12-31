# Changelog

## [1.0.2] – 2026-12-31

- Fixed Full tray state when another Lite or Full window owns the request: the menu now shows that the request is active, offers **Turn Off**, and disables Mode and Duration edits.
- Kept the tray checkbox unchecked and reported the reason when the tray API is unavailable.
- Added regression checks for missing tray support, remote tray state, and four simultaneous Lite/Full x86/x64 windows.
- Audited all four images. Lite x86/x64 remain byte-for-byte identical to v1.0.1; Full keeps its 20,992 B / 23,552 B sizes and changes only for tray state handling.
- Passed the six-test CMake CI suite, the x86/x64 legacy ABI checks, and portable ZIP round-trip validation.

## [1.0.1] – 2026-12-31

- Vertically centered Lite's status and credit text with the existing native controls; a one-time startup repaint keeps the credit visible through Off/On and minimize/restore.
- Compared twenty interleaved runs against v1.0.0. Lite's private working-set median fell by 4 KB x86 and stayed level x64; one-run peaks varied on both builds.
- Kept Full byte-for-byte identical to v1.0.0. Full working-set trimming and deferred tray loading were tested and rejected because each added work to a later user action.
- Confirmed that the user's 0.6 MB figure is in the private working-set range: Lite measured about 0.41 MB x86 and 0.38 MB x64 on this host.
- Verified all four editions and architectures with the Windows CMake CI preset: PE validation, static analysis, GUI/CLI smoke, and restore retry all pass.
- Recorded memory ranges and rejected experiments in `BASELINE.md`.

## [1.0.0] – 2026-12-30

- Added compile-time Lite and Full editions from the shared C/Win32 source.
- Added Full display/system modes, bounded timed operation, AC-aware requests, PID and process-name binding, CLI control, and an optional notification-area icon.
- Added four-target build output, PE/import/string/resource verification, static analysis, ABI checks, and a Windows smoke suite.
- Added an app icon for Full; Lite omits the Full icon resource and icon load at compile time.
- Kept the original one-time Lite working-set trim after a repeated trimmed/untrimmed comparison showed a large resident working-set reduction with overlapping private-byte ranges.
- Added native window-state screenshots, an Off/On demonstration GIF, and a repository social preview.
- Retained retry loops after CLI restore failures so a temporary restore failure does not immediately abandon the process that owns the request.
- Added a version-by-version compatibility report and exact external blockers for legacy runtime, hosted CI, GitHub publishing, and WinGet.
- Check the result of power-state requests before changing the visible state.
- Narrow the legacy fallback to the screen-saver active setting and report that limited behavior separately.
- Handle message-loop failure with a nonzero exit code.
- Record the original executable hashes, runtime measurements, and compatibility findings in `BASELINE.md`.
- The latest ten-trial Lite comparison keeps private-byte maxima within Original; x86 peak-working-set and x64 active working-set maxima remain above Original, so the strict memory ceiling remains unverified.
- Restored the centered Lite status and the “KeepScreenOn by richie-rich90454 written in 2026” credit line.
- Coordinated all Lite/Full GUI instances in one Windows session with a shared request owner, message-driven status updates, and forwarded toggles; no worker thread or status polling was added.
- Switched the four-target build to Clang `-Oz` after it reduced each Full executable by 512 bytes with no Lite size change.
- Split the implementation into responsibility-based source modules while preserving one optimized translation unit and all four existing executable hashes.
- Added CMake targets and presets, a CMake-backed PowerShell wrapper, PE/static/runtime/restore-retry CTest coverage, and a tag-triggered release workflow.
- Pinned the CI toolchain and GitHub Actions to current compatible Windows releases; release bundles include portable ZIPs, raw executables, a source archive, validation data, and SHA-256 checksums.

The release notes retain the limits of the available evidence: legacy Windows runtime behavior, actual physical power behavior, and the strict Lite memory ceiling have not been established. Hosted CI runs the same checks before a tag can publish assets.

## [Initial Release] – 2026-06-20

- Initial one-window native Win32 application.
- CRT-free build commands for x86 and x64 compilers.
- Dynamic lookup of `SetThreadExecutionState` with an older-OS fallback.
