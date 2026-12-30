# KeepScreenOn 1.0.0 verification

These results were produced on the local Windows 11 x64 host, reported as
`Microsoft Windows NT 10.0.26300.0`, with CMake 4.4.2, Ninja 1.13.2,
clang-cl/LLD 23.0.0git, and Windows SDK 10.0.26100.0. Local outputs are under
ignored `build/` directories and are not public downloads.

## CMake build and binary checks

Both `windows-release` and `windows-ci` CMake presets configured and built
successfully. The CI preset also built the isolated restore-test executable in
`build/restore-test/`, outside the four release outputs.

The PE verifier passed for all four executables. Their sizes and SHA-256
hashes match the prior candidates byte-for-byte:

| Target | Bytes | SHA-256 |
| --- | ---: | --- |
| Lite x86 | 5,632 | `04101221C8A9BDA04000343BB4ACAD8CB2A95F2E488B7F2FA598669E91FC44B1` |
| Lite x64 | 6,656 | `95256B6DB1B54A7BA47E192F004E1010521E22A68EAF385AACCFF641E0FA17DF` |
| Full x86 | 20,992 | `2C1D9249852A16B54C8413480F5515BBBD908AD47932F6242C5317A972CCB549` |
| Full x64 | 23,552 | `2DF079604D8CAA88B364CBC3E3C12B82DC22CABE8554882B61EFB06882547F69` |

The verifier checked PE32/i386 or PE32+/AMD64, GUI subsystem and legacy
version fields, entry point, stack reserve, static imports, runtime
dependencies, edition strings, and resource contents. Lite has no resource
section; Full contains its icon. Only KERNEL32.dll and USER32.dll are
statically imported.

## CTest and wrapper checks

`ctest --preset windows-ci --parallel 1` passed all four tests: PE validation,
Clang static analysis, Windows smoke, and restore retry. Total test time was
93.82 seconds on the final module layout; the smoke suite took 78.54 seconds.
Restore retry injected three failures, accepted a second
cancellation while retrying, and confirmed cleanup and owner release.

The compatibility wrapper also passed a Lite x64 build and PE check, plus a
Full x64 restore-test build and recovery run. A Lite-only CMake configuration
also built and verified x86 and x64 with `llvm-rc` unavailable. The final
`tests/Package.ps1` run packages all four CMake-built executables as portable
ZIPs, extracts them, and confirms round-trip executable hashes.

The Windows smoke suite checked Full CLI help, status and cancellation,
system-only and AC-aware requests, PID/name process waits, all four GUI
launch/toggle/resize/minimize/restore/close flows, Full tray enable/disable,
Lite/Lite, Full/Full and mixed Lite/Full shared status, forwarded toggles,
late-join synchronization, and one-minute expiration.

## Performance and limits

The split modules compile into one translation unit. All four release images
are byte-for-byte unchanged from the preceding candidates, so the split and
CMake transition add no executable size or runtime code changes. The existing
Lite measurements remain in [BASELINE.md](BASELINE.md): sampled CPU was 0% at
one-second resolution, private-byte maxima stayed within Original, and some
peak working-set readings exceeded the observed Original range. The strict
Lite memory ceiling remains unverified.

The pushed `main` workflow run [52756075457](https://github.com/richie-rich90454/KeepScreenOn/actions/runs/52756075457)
and the tag-triggered v1.0.0 release run
[52756155929](https://github.com/richie-rich90454/KeepScreenOn/actions/runs/52756155929)
both passed. The latter installed the pinned toolchain, built and tested all
four release targets plus the restore-test executable, packaged the assets,
and published the
[v1.0.0 release](https://github.com/richie-rich90454/KeepScreenOn/releases/tag/v1.0.0).
Legacy Windows runtime and actual physical display/sleep/AC behavior remain untested; see
[COMPATIBILITY.md](COMPATIBILITY.md) and
[DISTRIBUTION_BLOCKERS.md](DISTRIBUTION_BLOCKERS.md).
