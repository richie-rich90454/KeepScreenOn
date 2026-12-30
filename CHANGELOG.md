# Changelog

## Unreleased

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
- The repeated final Lite comparison still shows 4–8 KiB private-counter maximums above the original observed range; the strict memory ceiling remains unverified.

The Unreleased binaries are local build candidates. Legacy Windows runtime behavior, physical power behavior, hosted CI, and public distribution remain unverified or externally blocked.

## [Initial Release] – 2026-06-20

- Initial one-window native Win32 application.
- CRT-free build commands for x86 and x64 compilers.
- Dynamic lookup of `SetThreadExecutionState` with an older-OS fallback.
