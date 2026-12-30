# Contributing

KeepScreenOn is a small C and Win32 project. Source responsibilities live in
`src/core`, `src/lite`, `src/full`, `src/ui`, and `src/app`; `KeepScreenOn.c`
includes them in one translation unit so size optimization can see the whole
program. Keep Full-only features behind compile-time edition flags. Avoid
runtime dependencies, worker threads, polling, and persistent settings unless
a concrete feature requires them.

## Build and verification

Use CMake 3.25 or newer, Ninja, LLVM `clang-cl` and `lld-link`, and a Windows
10 SDK. Full targets also need `llvm-rc`; a Lite-only build does not. Build
and run the release checks with:

```powershell
cmake --preset windows-release
cmake --build --preset windows-release --parallel
ctest --preset windows-release --parallel 1
```

The `windows-ci` preset includes the isolated restore-retry test executable
and all four release targets:

```powershell
cmake --preset windows-ci
cmake --build --preset windows-ci --parallel
ctest --preset windows-ci --parallel 1
```

Do not distribute the restore-test executable. The CI workflow also packages
the four portable ZIPs, source archive, raw executables, and checksums when a
tag matches `VERSION`.

## Change guidelines

- Preserve the CRT-free standalone images and the current x86/x64 PE settings.
- Keep the Lite window centered and keep its 2026 author credit centered.
- Keep GUI state sharing message-driven; do not add periodic polling.
- Document process-name binding as a snapshot of currently running matches.
- Separate compile/PE evidence from runtime evidence. A successful build does
  not verify actual sleep behavior or legacy Windows compatibility.
- For memory changes, compare private bytes and working set separately using
  the procedure in [BASELINE.md](BASELINE.md). Do not describe working-set
  trimming as reduced committed memory.
- Update the README, requirements ledger, release notes, or changelog when
  behavior or verification evidence changes.

## Reporting an issue

Include the Windows version, x86 or x64, edition, exact executable, compiler
if locally built, and reproduction steps. Report security-sensitive problems
using [SECURITY.md](SECURITY.md).
