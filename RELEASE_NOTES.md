# KeepScreenOn 1.0.1

KeepScreenOn 1.0.1 provides four portable, standalone Windows executables:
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

## Build and verification

The CMake build creates all four edition/architecture targets, keeps the
legacy PE metadata and CRT-free imports, and embeds the icon only in Full.
Release executables are built with Clang `-Oz`. Lite's status and credit text
are vertically centered, and one synchronous repaint after showing the window
keeps the credit visible in the first frame, while Off or On, and after
restoring a minimized window. Lite keeps its existing
one-time working-set trim. The source is divided into
responsibility-based modules and compiled as one translation unit to preserve
whole-program optimization. Full retains the v1.0.0 runtime and executable
hashes.

The Windows CI workflow builds and checks PE headers, imports, resources,
edition strings, static analysis, GUI/CLI smoke behavior, shared-state
synchronization, timed expiration, and restore retry recovery. A version tag
publishes the portable archives, executables, source archive, validation
reports, and SHA-256 checksums after those jobs pass.

## Compatibility limits

The x86 image targets PE subsystem 4.0 and i386 instructions, but legacy
Windows 95/98/ME/NT 4.0/2000 runtime behavior has not been verified. The
Windows 11 smoke tests do not verify actual display timeout, automatic sleep,
explicit user sleep, shutdown restoration, or a physical AC transition. The
strict Lite memory ceiling also remains unverified because some measured peak
working-set values exceeded the observed Original range. See
[COMPATIBILITY.md](COMPATIBILITY.md) and [BASELINE.md](BASELINE.md) for the
measured limits.
