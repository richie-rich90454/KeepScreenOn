# Distribution blockers and repository setup

The source, four local builds, test evidence, portable ZIP packages, and a
source archive from the candidate commit recorded in `source-archive.json` are
prepared in this checkout. Publishing
them requires external access that is currently unavailable.

## GitHub release and repository metadata

- `gh auth status` was run. GitHub CLI reports that the saved token for
  `richie-rich90454` is invalid and asks for a new login.
- No public release URLs exist yet, so this checkout cannot verify release
  downloads or create a WinGet manifest with honest URLs and hashes.
- Repository description, topics, About fields, and uploaded social preview
  cannot be changed with the invalid credential. The local preview artwork is
  `assets/social-preview.png`.
- No associated project website was found in the checked-out files. The
  repository website field should remain empty until there is a maintained
  project site.

Suggested GitHub description:

> A tiny portable native Win32 utility that keeps Windows awake, with Lite and Full editions built from one C source.

Suggested topics: `windows`, `win32`, `c`, `keep-awake`, `power-management`,
`portable`, `utility`. These describe the repository and do not claim verified
Windows 95 runtime compatibility.

Remaining external steps: restore valid GitHub CLI authentication, upload the
social preview, set the About description/topics, publish a release only after
release gates pass, then use its stable asset URLs for package submission.

## WinGet

- The `winget.exe` app-execution alias exists, but both `winget --version` and
  manifest-validation attempts failed before process startup because Windows
  could not access the alias target in this environment.
- No public release asset URL exists, so a manifest cannot be completed with
  verified installer URLs and checksums.
- Lite and Full package identifiers have not been confirmed as available in
  the current community source.

Remaining steps: run `winget search` and confirm both identifiers on a working
Windows Package Manager installation; publish stable versioned ZIP assets;
calculate their release SHA-256 values; author portable manifests; run
`winget validate --manifest`; test install, upgrade, and uninstall behavior;
then submit the manifests. No manifests with placeholders are committed.
The submission requirements and local validation steps are documented in
[WinGet Authoring](https://github.com/microsoft/winget-pkgs/blob/master/doc/Authoring.md)
and [WinGet validation](https://learn.microsoft.com/en-us/windows/package-manager/winget/validate).

## Legacy and physical power verification

- `Get-Command` found no `qemu-system-x86_64`, `qemu-system-i386`, `bochs`,
  `VBoxManage`, or `vmrun` executable in PATH.
- No Windows 95/98/ME/NT 4.0 system or supported legacy emulator is attached to
  this workspace. A PE header inspection cannot replace a runtime test.
- The available Windows 11 host allows GUI and CLI smoke tests, but does not
  provide a safe, controlled measurement of actual display timeout, automatic
  sleep, explicit user sleep, shutdown, or a physical AC-to-battery transition.

Remaining steps: run the x86 executable in an authentic Windows 95-compatible
VM or hardware image; test the legacy screen-saver save/restore and failure
paths; test the later legacy releases; and test real display/system idle and AC
transition behavior on suitable hardware. Until then, these are not verified
release claims.
