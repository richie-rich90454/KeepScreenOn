# KeepScreenOn 1.0.2 verification

The local checks ran on Windows 11 x64 (`Microsoft Windows NT 10.0.26300.0`)
with CMake 4.4.2, Ninja 1.13.2, clang-cl/LLD 23.0.0git, and Windows SDK
10.0.26100.0. Outputs were written under ignored `build/` directories.

## Build and PE validation

The `windows-ci` CMake preset configured and built all four release images and
the isolated Full restore-test image. PE validation passed for all four
release images. They use the expected x86/x64 PE formats, GUI subsystem and
legacy version fields, entry points, stack reserves, imports, and Full-only
icon resources. All four remain CRT-free and statically import only
KERNEL32.dll and USER32.dll.

| Target | Bytes | SHA-256 |
| --- | ---: | --- |
| Lite x86 | 5,632 | `98D643E2A243BD6A54F825A5CA8E35FBCC5312BCAB3DB82888CC460AAF23363A` |
| Lite x64 | 6,656 | `299D74E13A269F629B6BEB4D393344FA2729489E5455013154756FA697B359E8` |
| Full x86 | 20,992 | `26FDEB5E9036BDE40F56749A943E141D38FFA8F5AF8FB417E19142FD7A1D3B48` |
| Full x64 | 23,552 | `97815FF4589F501E7362F17CFF98466C7F340D3C6C7992BE2F72D4E1D2C69E74` |

The Lite hashes match v1.0.1 exactly. Full retains its previous image sizes;
the hashes change because the tray labels and passive-configuration behavior
were corrected.

## Automated checks

`ctest --preset windows-ci --parallel 1` passed all six tests in 93.16 seconds:

- PE validation and Clang static analysis.
- GUI/CLI smoke: launch, status, toggles, timer, process-bound requests,
  resize, minimize/restore, and close behavior.
- Lite/Lite, Full/Full, mixed Lite/Full, and four-way Lite/Full x86/x64 shared
  state, including forwarded toggles and late-join synchronization.
- Restore retry after three injected failures, cancellation while retrying,
  cleanup, and request-owner release.
- Tray unavailable checkbox reset and explanation.
- Tray menu labels and Mode/Duration availability for Off, local-owner, and
  remote-owner states.

The x86 and x64 `PROCESSENTRY32A` ABI checks and edition-flag exclusivity
checks passed. `tests/Package.ps1` created each portable ZIP, extracted it, and
confirmed that the executable hash survived the round trip.

## Runtime and compatibility limits

Lite is byte-for-byte identical to v1.0.1, so the Full-only tray corrections
add no Lite code, memory, or CPU work. The new Full checks run when the tray
menu is built or an unavailable tray is enabled; no timer or polling path was
added. The existing Lite memory results and their limits remain in
[BASELINE.md](BASELINE.md).

The host did not provide a usable tray icon, so tray registration and the real
context popup could not be exercised end to end. The unavailable-tray path and
menu state logic were checked in isolated test builds. Legacy Windows runtime
behavior, physical display/system sleep, physical AC transitions, and shutdown
restoration on an older runtime remain unverified; see
[COMPATIBILITY.md](COMPATIBILITY.md) and
[DISTRIBUTION_BLOCKERS.md](DISTRIBUTION_BLOCKERS.md).
