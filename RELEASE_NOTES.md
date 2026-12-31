# KeepScreenOn 1.0.2

KeepScreenOn 1.0.2 provides four portable, standalone Windows executables:
Lite and Full for x86 and x64. The program is written in C and Win32, uses no
CRT or installer, and stores no persistent settings.

## Editions

- Lite provides a centered one-button interface, centered On/Off status, and
  the credit “KeepScreenOn by richie-rich90454 written in 2026.”
- Full adds display/system modes, indefinite and timed operation, AC-aware
  requests, PID and process-name binding, CLI activation/status/cancellation,
  and an optional notification-area icon.
- Lite and Full windows share request ownership and status within a Windows
  session. Updates and forwarded toggles use window messages, with no polling
  timer or worker thread.
- Full's tray menu reflects requests owned by another Lite or Full window,
  offers the correct Turn Off action, and disables Mode and Duration while the
  request is remote. The tray checkbox clears when Windows cannot provide the
  notification-area API.

## Build and verification

The CMake build creates all four edition/architecture targets, keeps the
legacy PE metadata and CRT-free imports, and embeds the icon only in Full.
Release executables are built with Clang `-Oz`. Lite's status and credit text
are vertically centered, and one synchronous repaint after showing the window
keeps the credit visible in the first frame, while Off or On, and after
restoring a minimized window. Lite keeps its existing
one-time working-set trim. The source is divided into
responsibility-based modules and compiled as one translation unit to preserve
whole-program optimization. Lite's v1.0.2 images are byte-for-byte identical
to v1.0.1. Full keeps its 20,992-byte x86 and 23,552-byte x64 image sizes.

The Windows CI workflow builds and checks PE headers, imports, resources,
edition strings, static analysis, GUI/CLI smoke behavior, four-way shared-state
synchronization, timed expiration, restore retry recovery, and tray error and
remote-state behavior. A version tag
publishes the portable archives, executables, source archive, validation
reports, and SHA-256 checksums after those jobs pass.

## Audit scope and limits

The local CMake CI preset passed all six tests. The legacy ABI compile and
portable ZIP round trips also passed. The host rejected tray icon registration,
so the unavailable-tray path was tested directly; menu state logic was covered
with a dedicated test build. Physical display sleep, AC transitions, and legacy
Windows runtime behavior remain unverified.

## Compatibility limits

The x86 image targets PE subsystem 4.0 and i386 instructions, but legacy
Windows 95/98/ME/NT 4.0/2000 runtime behavior has not been verified. The
Windows 11 smoke tests do not verify actual display timeout, automatic sleep,
explicit user sleep, shutdown restoration, or a physical AC transition. The
strict Lite memory ceiling also remains unverified because some measured peak
working-set values exceeded the observed Original range. See
[COMPATIBILITY.md](COMPATIBILITY.md) and [BASELINE.md](BASELINE.md) for the
measured limits.
