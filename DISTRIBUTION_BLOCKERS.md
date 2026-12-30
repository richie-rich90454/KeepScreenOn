# Distribution and release status

The v1.0.0 CMake build and local validation pass. The GitHub Actions workflow
now rebuilds and tests the four binaries, creates portable ZIPs, raw
executables, a source archive and SHA-256 list, then publishes them when a tag
matches `VERSION`. No tag has been pushed from this checkout, so there are no
public release assets or download URLs yet.

## GitHub repository metadata

- The saved local GitHub CLI credential is invalid. This does not block the
  release workflow, which uses its scoped Actions token after verification.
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

- No public release asset URL exists until the verified release workflow runs.
- Lite and Full package identifiers have not been confirmed as available in
  the current community source.
- The local `winget.exe` app-execution alias failed before process startup.

After a public release, confirm both identifiers, author portable manifests
with the published ZIP URLs and SHA-256 values, run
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
