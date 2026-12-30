# Distribution and release status

The v1.0.0 release is published at
<https://github.com/richie-rich90454/KeepScreenOn/releases/tag/v1.0.0>.
Commit `3c2b0d8` is on `main` and tagged `v1.0.0`. Hosted Actions run
52756155929 passed its pinned toolchain check, four-target build, PE and
static-analysis checks, Windows smoke suite, restore-retry check, and
packaging; the release job published 14 assets. Legacy runtime, strict Lite
memory, and physical power checks remain open and are disclosed in the release
notes.

## GitHub repository metadata

- The GitHub CLI OAuth credential has `repo` but not `workflow` scope. The
  `main` and `v1.0.0` refs were pushed with the configured SSH key; the release
  workflow used its scoped Actions token.
- The repository description, topics, About fields, and social preview have
  not been updated on GitHub.
- No maintained project website was found in the checkout; leave the website
  field empty until one exists.

Suggested GitHub description:

> A tiny portable native Win32 utility that keeps Windows awake, with Lite and Full editions built from optimized C source modules.

Suggested topics: `windows`, `win32`, `c`, `keep-awake`, `power-management`,
`portable`, `utility`. These do not claim verified Windows 95 runtime
compatibility.

## WinGet

- The release provides versioned Lite and Full x86/x64 ZIPs with public URLs
  and SHA-256 values.
- Lite and Full package identifiers have not been confirmed as available in
  the current community source.
- The local `winget.exe` app-execution alias failed before process startup.

If pursuing WinGet distribution, confirm both identifiers, author portable
manifests with the published ZIP URLs and SHA-256 values, run
`winget validate --manifest`, test install/upgrade/uninstall, and submit them.
No manifest with placeholder URLs is committed.

## Legacy and physical power verification

- No Windows 95/98/ME/NT 4.0/2000 system or supported legacy emulator is
  attached to this workspace. PE inspection does not establish runtime
  compatibility.
- The available Windows 11 host supports GUI and CLI smoke tests, but does
  not provide controlled verification of real display timeout, automatic
  sleep, explicit user sleep, shutdown restoration, or a physical AC
  transition.
- Some Lite peak-working-set values exceed the observed Original range, so
  the strict Lite memory ceiling remains unverified.

These limits are recorded in [COMPATIBILITY.md](COMPATIBILITY.md),
[BASELINE.md](BASELINE.md), and [VERIFICATION.md](VERIFICATION.md).
