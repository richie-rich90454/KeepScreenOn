# Verification report

Local Windows 11 x64 host: `Microsoft Windows NT 10.0.26300.0`. Commands and
reports below refer to the current checkout. Local build and package outputs
are under ignored `build/` directories, not published release assets.

## Build and static inspection

`build.ps1 -Edition All -Architecture All -OutputDirectory build\release`
completed for the four shared-source configurations. A second build into
`build\repro` produced the same SHA-256 for each executable. Tool provenance
is recorded in the generated `build-manifest.json` files.

A Lite x86 build also passed with `llvm-rc` removed from `PATH`, while
`clang-cl`, `lld-link`, and `llvm-readobj` remained available. Full resolves
the resource compiler because it embeds the icon; Lite does not require it.

The verifier checked PE32/i386 or PE32+/AMD64, GUI subsystem, OS and subsystem
versions, entry point, stack reserve, static imports, runtime dependencies,
edition-specific strings, and resources. Only `KERNEL32.dll` and `USER32.dll`
are statically imported. No CRT or managed runtime is imported. Full contains
the custom icon resource; Lite has no resource section and no `LoadIconA`
import. Exact values are in `build/release/pe-validation.json`.

`tests/Analyze.ps1` runs Clang static analysis for Lite and Full on x86 and
x64, then compiles the process-entry structure ABI assertions and checks that
both-disabled and both-enabled edition flags are rejected.

## Runtime smoke suite

`tests/Smoke.ps1 -BuildDirectory .\build\release` passed on the Windows 11
host. The suite uses real executable processes and native windows. It covered:

- Full CLI help, x86 CLI startup, CLI status, argument/exit-code validation,
  invalid PID, and missing process name.
- Full CLI activation, status, cancellation, system-only mode, and AC-aware
  activation on the host's current power source.
- PID termination and process-name monitoring with multiple matching
  processes, including Full x86.
- Lite x86/x64 and Full x86/x64 window launch, toggle, resize, minimize,
  restore, and normal close.
- Full tray enable/disable path; Lite/Lite, Full/Full, and mixed Lite/Full
  pairs were checked for status broadcast, forwarded toggles, and late-join
  status sync; and the one-minute monotonic timed expiration.

The run report is generated at
`build/release/test-output/smoke-report.json`. The tests verify API calls and
application state transitions. Cross-instance GUI coordination uses a
session-local mutex and window messages; the tested build creates no extra
worker thread or polling timer for it. The tests do not observe actual display sleep,
automatic system sleep, explicit user sleep, shutdown, or a physical AC
transition. Native operating-system restore failure, legacy fallback
restoration, and shutdown restoration remain untested.

## Deterministic restore-retry test

`build.ps1 -Edition Full -Architecture x64 -TestRestoreFailures
-OutputDirectory build\restore-test` builds a separate test-only executable.
The compile-time hook defaults off and is absent from the four release
candidates. `tests/RestoreRetry.ps1` injects three failed restoration results,
sends another `--off` while retrying, and checks that the owner eventually
exits successfully and `--status` reports no active request. The test passed
on the same Windows 11 host; its report is
`build/restore-test/test-output/restore-retry-report.json`.

This verifies retry-loop control flow and cleanup after simulated failures.
It does not force the operating system's real `SetThreadExecutionState` or
legacy screen-saver API to fail, and it does not replace shutdown or legacy
runtime testing.

## Memory and packages

The latest ten-trial Original/Lite/Lite-untrimmed comparison is described in
[BASELINE.md](BASELINE.md); raw data is in
`build/memory-final5/lite-measurements.json`. Private-byte maxima stayed
within Original. The x86 Lite peak-working-set maximum was 36,864 B above
Original and the x64 active working-set maximum was 16,384 B above. CPU was
0% at one-second sample resolution in idle and active states. The hard memory
ceiling remains unverified.

`tests/Package.ps1` created four versioned portable ZIP files, extracted each
one, and confirmed that the executable hash survived the round trip. The
generated package hashes and executable hashes are recorded in
`build/packages/release-package.json` and `build/packages/SHA256SUMS.txt`.
`KeepScreenOn-0.2.0-source.zip` was generated with `git archive` from the
candidate commit; its contents and commit are recorded in
`build/packages/source-archive.json`, and its SHA-256 is appended to
`SHA256SUMS.txt`. These are local artifacts, not published downloads.

## Not run or not established

- No hosted GitHub Actions run has occurred from this checkout.
- No Windows 95/98/ME/NT 4.0/2000 runtime was available; the PE target is
  inspected but legacy runtime compatibility is not claimed.
- Legacy fallback activation/restoration, old-shell tray behavior, actual
  physical display/system sleep, power-source transitions, and shutdown
  restoration were not observed.
- WinGet schema validation and submission were not possible because the local
  WinGet app-execution alias could not start and no public release URLs exist.
- GitHub metadata and release publication were not possible because the saved
  GitHub CLI token is invalid.
