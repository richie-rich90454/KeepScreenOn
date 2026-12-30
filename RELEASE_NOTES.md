# KeepScreenOn 0.2.0 — local candidate, not published

This is the first complete dual-edition engineering candidate. It has not been
tagged or published as a release because the strict Lite memory ceiling and
legacy/power behavior gates remain open.

## Included

- Four standalone CRT-free x86/x64 Lite and Full executables built from one
  C/Win32 source file.
- Lite immediate activation, normal restoration, and the limited legacy
  screen-saver fallback.
- Full display/system modes, indefinite and timed operation, custom duration,
  AC-aware requests, PID and process-name binding, CLI status/cancellation,
  and optional tray support.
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
  optional tray enable/disable, and multiple-instance/reopen checks.
- The five-trial Lite comparison and exact hashes are recorded in
  [BASELINE.md](BASELINE.md); the hard private-memory ceiling is still
  unverified because a few maximum private counters exceed the original
  observed maximum by 4–8 KiB.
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
