# Contributing

KeepScreenOn is intentionally a small C and Win32 project. Keep the application in `KeepScreenOn.c` unless a specific technical need makes another source file necessary. Avoid adding runtime dependencies, background work, and persistent state without a concrete benefit.

## Before opening a pull request

1. Read the current implementation and the compatibility notes in [README.md](README.md) and [BASELINE.md](BASELINE.md).
2. Run `build.ps1` with the installed Clang/LLD and Windows SDK. The script builds x86 and x64 candidates; Windows 95 runtime compatibility is not verified.
3. Run the executable on the Windows versions you can access. List the exact version, architecture, compiler, command, and actions tested.
4. Separate build evidence from runtime evidence. A successful compile does not verify power behavior or legacy compatibility.
5. If a change affects memory, measure private bytes and working set separately using the baseline procedure. Do not describe a working-set trim as reduced committed memory.
6. Update the README or changelog when user-visible behavior or compatibility claims change.

## Pull requests

- Keep each change focused and explain its user-visible effect.
- Preserve the CRT-free, native Win32 design when possible.
- Include compiler warnings and tool output that help reviewers reproduce the result.
- Note any Windows API that is dynamically resolved and the platforms where it was exercised.
- Do not claim Windows 95, sleep-prevention, or display behavior based only on PE headers or compilation.

## Reporting an issue

Use the issue templates and include the Windows version, x86 or x64 binary, exact reproduction steps, and whether the application was built locally or downloaded. Report security-sensitive problems using [SECURITY.md](SECURITY.md).
