# KeepScreenOn 0.2.0 — local candidate, not published

This is the first complete dual-edition engineering candidate. It has not been
tagged or published as a release because the strict Lite memory ceiling and
legacy/power behavior gates remain open.

## Included

- Four standalone CRT-free x86/x64 Lite and Full executables built from one
  C/Win32 source file.
- Lite immediate activation, normal restoration, and the limited legacy
  screen-saver fallback, with centered status and the original 2026 author
  credit.
- Full display/system modes, indefinite and timed operation, custom duration,
  AC-aware requests, PID and process-name binding, CLI status/cancellation,
  and optional tray support.
- Shared On/Off request state across Lite and Full GUI windows in one Windows
  session. Window messages forward toggles and status changes without a
  worker thread or periodic polling.
- The build uses Clang `-Oz`; this reduced the Full images by 512 bytes each
  while the Lite image sizes stayed unchanged.
- A shared build script, compile-time feature exclusion, PE/import/resource
  validation, Clang analysis, ANSI process-structure ABI checks, and Windows
  GUI/CLI smoke coverage.
- Native icon asset, social preview, verified app-state screenshots, and a
  short Off/On demonstration GIF.
- Compatibility, security, measurement, and distribution-blocker
  documentation.

## Verification record

- All four local candidates built and passed PE/import/string/resource checks.
- Clang static analysis passed for both editions and architectures.
- The Windows 11 x64 smoke suite passed CLI validation, status/cancellation,
  system-only and AC-aware requests, PID/name process waits, the one-minute
  timeout, all four GUI launches/toggles/resizes/minimize/restore/close flows,
  optional tray enable/disable, same-edition and mixed-edition shared-state
  checks, forwarded toggles, late-join status sync, and timed expiry.
- The ten-trial Lite comparison and exact hashes are recorded in
  [BASELINE.md](BASELINE.md). Private-byte maxima stayed within Original. The
  x86 peak-working-set maximum and x64 active working-set maximum exceed the
  observed Original range, so the strict Lite memory ceiling remains
  unverified.
- Four portable executable ZIPs and a source ZIP from the candidate commit are
  available as local artifacts under `build/packages/`; checksums are in
  `SHA256SUMS.txt`.

## Open release gates

- Windows 95/98/ME/NT 4.0/2000 runtime and legacy fallback tests have not been
  run; no compatible VM/emulator is available here.
- Actual display timeout, automatic system sleep, explicit user sleep,
  shutdown, and physical AC transition behavior were not tested.
- The hosted GitHub Actions workflow has not run from this checkout.
- Public GitHub metadata, releases, and WinGet submissions are blocked by an
  invalid stored GitHub CLI token and a WinGet alias that cannot start in this
  environment. No public URLs or package identifiers have been asserted.

See [COMPATIBILITY.md](COMPATIBILITY.md) and
[DISTRIBUTION_BLOCKERS.md](DISTRIBUTION_BLOCKERS.md) for exact evidence and
remaining steps.
