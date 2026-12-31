# Requirements traceability

This ledger began with the v1.0.0 public release and is audited through v1.0.2. Each row has one of
the six states requested by the continuation directive. `VERIFIED` means the
cited test or inspection ran; it does not extend beyond that evidence. The
release passed hosted CI; remaining compatibility, hardware, and distribution
gates are listed separately and do not imply tests that were not run.

| ID | Requirement | Implementation | Evidence | Status |
|---|---|---|---|---|
| R0.1 | Preserve the existing repository and meaningful history | Continue from `1b09911`; keep the original source commit and baseline | `git log`; original source remains in history | VERIFIED |
| R0.2 | Maintain an explicit persistent ledger using only the six allowed states | This file | Rows below use the specified state vocabulary | IMPLEMENTED |
| A1 | Keep application implementation in pure C | `src/` modules included by `KeepScreenOn.c` | Build uses `/TC`; all four targets compile the module set | VERIFIED |
| A2 | Use native Win32 GUI APIs and controls | `src/ui/` and edition modules | Native windows, controls, messages; screenshots and smoke suite | VERIFIED |
| A3 | Keep one principal application translation unit | `KeepScreenOn.c` includes responsibility-based modules | CMake compiles all modules together for whole-program optimization | VERIFIED |
| A4 | Build Lite and Full from shared power/lifecycle code | Compile-time branches in `src/` modules | Four-target build and PE reports | VERIFIED |
| A5 | Enforce mutually exclusive `KEEPSCREENON_LITE` / `KEEPSCREENON_FULL` flags | Preprocessor guard and build flags | `tests/LegacyAbi.ps1` negative flag checks | VERIFIED |
| A6 | Remove unused Full code and icon handling from Lite at compile time | Conditional compilation; Lite omits icon resource/load | `tests/Verify-Binaries.ps1` checks strings, imports, and sections | VERIFIED |
| A7 | Make both editions standalone with no plugin/shared-runtime dependency | Static executables | PE imports limited to KERNEL32/USER32; no CRT/CLR | VERIFIED |
| A8 | Avoid GUI frameworks and unnecessary runtime assets | Native controls; Full icon as PE resource | Source and PE inspection | VERIFIED |
| L1 | Preserve Lite's immediate On/Off workflow | Shared request core and minimal window | All four GUI toggles passed on Windows 11 | VERIFIED |
| L2 | Keep the limited legacy screen-saver fallback and explain its limits | `SystemParametersInfoA` active-setting save/disable/restore | Source and docs; legacy runtime path not exercised | IMPLEMENTED |
| L3 | Restore the saved fallback setting on ordinary shutdown and report failure | Checked restore; GUI close retries; CLI retry loop | Source review and modern-host shutdown tests; legacy SPI path untested | IMPLEMENTED |
| L4 | Avoid Lite worker threads, polling, timers, settings, or external runtime dependencies | Compile-time Lite path; message-driven cross-instance sync | Source/PE review; shared-state smoke tests; observed process-resource counts in `BASELINE.md` | VERIFIED |
| L5 | Compare original and final Lite with an equivalent repeated method | Original executable hash checked by measurement script; ten interleaved runs | `BASELINE.md`; `build/memory-final5/lite-measurements.json` | VERIFIED |
| L6 | Measure private, working, peak, CPU, thread, handle, GDI, and USER counters | `tests/Measure-Lite.ps1` | Ten trial medians and min–max ranges for original, Lite, and untrimmed Lite in `BASELINE.md` | VERIFIED |
| L7 | Preserve ranges and investigate outliers without cherry-picking | Raw JSON plus paired trial comparison | Latest x86 peak-working-set maximum is 36,864 B above Original and x64 active working-set maximum is 16,384 B above; private maxima remain within range | VERIFIED |
| L8 | Evaluate the one-time working-set trim and its committed-memory trade-off | Interleaved trimmed and untrimmed Lite variants | About 5.8 MiB x86 / 5.2 MiB x64 lower working-set medians; private ranges overlap | VERIFIED |
| L9 | Demonstrate that every Lite memory metric stays at or below the original ceiling | Final trimmed Lite candidate | x86 peak-working-set maximum is 36,864 B higher; x64 active working-set maximum is 16,384 B higher | IN PROGRESS |
| F1 | Support display and system awake requests | `ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED | ES_CONTINUOUS` | Full GUI/CLI activation and status smoke tests; physical timeout not observed | IMPLEMENTED |
| F2 | Support system-awake mode while allowing display sleep | `ES_SYSTEM_REQUIRED | ES_CONTINUOUS` | CLI and GUI mode path passed; monitor sleep behavior not observed | IMPLEMENTED |
| F3 | Support indefinite operation and explicit cancellation | Full GUI and named-owner CLI | Activation/status/cancel smoke checks | VERIFIED |
| F4 | Support AC-aware mode and react to source changes | Dynamic power status lookup and `WM_POWERBROADCAST` handler | Host AC activation passed; physical AC transition remains untested | IMPLEMENTED |
| F5 | Support timed expiration with cleanup | Monotonic `GetTickCount` deadline and message-aware wait | One-minute CLI expiry test passed | VERIFIED |
| F6 | Offer 15m/30m/1h/2h/4h/8h/custom/indefinite durations | Native duration control and CLI duration parser | Source inspection; custom GUI value and one-minute CLI path passed | VERIFIED |
| F7 | Avoid periodic timer polling and tolerate system clock changes | Monotonic tick deadline; wait duration recomputed from remaining time | Source inspection; time-change-specific runtime test not needed for monotonic clock | VERIFIED |
| F8 | Bind to a PID and detect process termination | Opened process handle in GUI/CLI wait set | PID-bound termination smoke check | VERIFIED |
| F9 | Bind to all current matches of an executable name | One Toolhelp snapshot and waitable handles | Multiple-match CLI check passed on x64 and x86 | VERIFIED |
| F10 | Report invalid IDs, no match, access failure, and lookup races | Explicit process-open and identity checks | Invalid PID/missing-name tests passed; access-denied/race faults not injected | IMPLEMENTED |
| F11 | Define process-name creation-race behavior and avoid arbitrary selection | Snapshot semantics; image-name identity verification | README explanation and process-name multi-match tests | VERIFIED |
| F12 | Release power request when target process exits | Shared `StopRequest` cleanup | PID and name target-expiry smoke checks | VERIFIED |
| F13 | Support help, modes, activation, cancellation, timing, process targets, and status in one executable | Full CLI parser and dispatch before GUI setup | CLI help/status/activation/cancel/validation tests | VERIFIED |
| F14 | Return useful CLI messages/codes without initializing the GUI | CLI output and early dispatch | Help/validation/status tests; CLI does not create main window | VERIFIED |
| F15 | Provide optional tray state, toggle, mode/duration menu, and exit | Full-only shell notification icon and native menu | Enable/disable and unavailable paths pass; Off/local/remote menu labels and remote configuration lock are checked; actual popup actions remain untested because the host has no usable tray | IMPLEMENTED |
| F16 | Handle older tray structure size without service or worker thread | Dynamic `Shell_NotifyIconA`; `NOTIFYICONDATAA_V1_SIZE` | PE and source inspection; older Shell runtime not tested | IMPLEMENTED |
| F17 | Add no unnecessary persistent settings, startup behavior, or power-plan writes | No persistent configuration or power-plan API | Source/security review | VERIFIED |
| C1 | Target x86 PE32 for Windows 95-era image requirements | i386 target, `/march=i386`, PE OS/subsystem 4.0 | `pe-validation.json`; disassembly compiler target flag | VERIFIED |
| C2 | Use a separate appropriate x64 target | AMD64 PE32+, OS/subsystem 5.2 | `pe-validation.json` | VERIFIED |
| C3 | Investigate compiler/linker and genuine Win95 image constraints | Clang/LLD build with old PE settings and no static optional APIs | `COMPATIBILITY.md`; PE/import report | IMPLEMENTED |
| C4 | Inspect PE, imports, runtime, entry point, ABI, ANSI APIs, and instruction target | PE verifier, Clang target flags, ABI assertions | `tests/Verify-Binaries.ps1`, `tests/LegacyAbi.ps1`, PE report | VERIFIED |
| C5 | Runtime-test legacy fallback save/restore/failure and actual old Shell behavior | Requires Windows 95-compatible VM or hardware | No compatible VM/emulator installed; recorded in `DISTRIBUTION_BLOCKERS.md` | BLOCKED BY EXTERNAL CONSTRAINT |
| C6 | Document API availability across each requested Windows generation | Compatibility matrix and Microsoft API references | `COMPATIBILITY.md`; API docs distinguish documented minima from historical paths | IMPLEMENTED |
| C7 | Run the x86 executable on Windows 95 | Actual VM/emulator/hardware run | No `qemu`, Bochs, VBox, VMware, or legacy system available | BLOCKED BY EXTERNAL CONSTRAINT |
| C8 | Separate compile, inspection, launch, GUI, power, and full verification claims | Compatibility and verification reports | `COMPATIBILITY.md`, `VERIFICATION.md` | VERIFIED |
| C9 | Verify Windows 95 runtime compatibility | Actual Windows 95 run | No suitable runtime environment | BLOCKED BY EXTERNAL CONSTRAINT |
| C10 | Verify Windows 98 runtime compatibility | Actual Windows 98 run | No suitable runtime environment | BLOCKED BY EXTERNAL CONSTRAINT |
| C11 | Verify Windows 98 SE runtime compatibility | Actual Windows 98 SE run | No suitable runtime environment | BLOCKED BY EXTERNAL CONSTRAINT |
| C12 | Verify Windows ME runtime compatibility | Actual Windows ME run | No suitable runtime environment | BLOCKED BY EXTERNAL CONSTRAINT |
| C13 | Verify Windows NT 4.0 runtime compatibility | Actual NT 4.0 run | No suitable runtime environment | BLOCKED BY EXTERNAL CONSTRAINT |
| C14 | Verify Windows 2000 runtime compatibility | Actual Windows 2000 run | No suitable runtime environment | BLOCKED BY EXTERNAL CONSTRAINT |
| C15 | Verify Windows XP runtime compatibility | Actual Windows XP run | No suitable runtime environment | BLOCKED BY EXTERNAL CONSTRAINT |
| C16 | Verify Windows Vista runtime compatibility | Actual Vista run | No suitable runtime environment | BLOCKED BY EXTERNAL CONSTRAINT |
| C17 | Verify Windows 7 runtime compatibility | Actual Windows 7 run | No suitable runtime environment | BLOCKED BY EXTERNAL CONSTRAINT |
| C18 | Verify Windows 8 runtime compatibility | Actual Windows 8 run | No suitable runtime environment | BLOCKED BY EXTERNAL CONSTRAINT |
| C19 | Verify Windows 8.1 runtime compatibility | Actual Windows 8.1 run | No suitable runtime environment | BLOCKED BY EXTERNAL CONSTRAINT |
| C20 | Verify Windows 10 runtime compatibility | Actual Windows 10 run | No suitable runtime environment | BLOCKED BY EXTERNAL CONSTRAINT |
| C21 | Verify Windows 11 GUI/CLI application behavior | Real x86/x64 executable smoke suite | `build/release/test-output/smoke-report.json` | VERIFIED |
| C22 | Verify real display/system sleep and physical AC transition effects | Suitable Windows hardware with controlled timeout/power transition | Current host smoke tests check API/state paths only | BLOCKED BY EXTERNAL CONSTRAINT |
| V1 | Keep Lite minimal and native | One action, centered status, author credit, no custom icon load | Real Lite screenshots and GUI smoke test | VERIFIED |
| V2 | Expose Full settings without hiding the immediate action | Native mode/duration/process/AC/tray controls below main action | Full screenshots and smoke test | VERIFIED |
| V3 | Preserve OS-native legacy appearance without custom rendering | Native controls and ANSI APIs | Source inspection; old OS rendering not tested | IMPLEMENTED |
| V4 | Provide restrained app/social assets without runtime asset dependencies | Full icon resource, local screenshots/GIF/social preview | `assets/`; PE resources and screenshot capture | VERIFIED |
| B1 | Build `KeepScreenOn-Lite-x86.exe` | CMake target `KeepScreenOn-Lite-x86` | 5,632-byte local binary and SHA in `VERIFICATION.md` | VERIFIED |
| B2 | Build `KeepScreenOn-Lite-x64.exe` | CMake target `KeepScreenOn-Lite-x64` | 6,656-byte local binary and SHA in `VERIFICATION.md` | VERIFIED |
| B3 | Build `KeepScreenOn-Full-x86.exe` | CMake target `KeepScreenOn-Full-x86` | 20,992-byte local binary and SHA in `VERIFICATION.md` | VERIFIED |
| B4 | Build `KeepScreenOn-Full-x64.exe` | CMake target `KeepScreenOn-Full-x64` | 23,552-byte local binary and SHA in `VERIFICATION.md` | VERIFIED |
| B5 | Validate PE architecture, imports, runtime, entry point, resources, sizes, hashes | `tests/Verify-Binaries.ps1` | All four binaries passed twice; reproducible hashes match | VERIFIED |
| B6 | Preserve CRT-free operation | `/nodefaultlib`, custom compiler helpers only where needed | PE imports contain no CRT/CLR; all four verified | VERIFIED |
| B7 | Keep Lite-only builds independent of the resource compiler | CMake finds `llvm-rc` only when Full targets are enabled | Lite target builds have no resource compile step; Full targets retain the icon | VERIFIED |
| T1 | Test launch/window/toggle/resize/minimize/restore/close/reopen/multiple instances | `tests/Smoke.ps1` | All four targets; Lite/Lite, Full/Full, mixed Lite/Full, and four-way x86/x64 state broadcast, forwarded toggle, and late-join sync passed | VERIFIED |
| T2 | Test actual display sleep, system sleep, explicit sleep, and shutdown restoration | Suitable Windows hardware and real power transitions | No physical power or shutdown restoration test is available here | IN PROGRESS |
| T3 | Test physical AC-source transitions | Battery-capable hardware or suitable VM | Host current-source activation passed; transition not tested | BLOCKED BY EXTERNAL CONSTRAINT |
| T4 | Test Full presets, custom duration, expiration, CLI args, exit codes | Smoke suite and source checks | Custom 7-minute field and 1-minute CLI expiration; validation paths passed | VERIFIED |
| T5 | Test PID/name binding, multiple matches, exit, and invalid IDs | Smoke suite | PID, multiple process names, missing name, and invalid PID passed | VERIFIED |
| T6 | Test tray context menu actions and persistent settings | Native tray test and isolated menu-state check | Enable/disable and remote state logic passed; individual popup selections not automated because the host has no usable tray; no persistence exists | IMPLEMENTED |
| T7 | Keep real runtime tests distinct from mocks | Real process/GUI smoke test | `VERIFICATION.md` identifies actual scope and limits | VERIFIED |
| T8 | Test x86/x64 on available modern OS and legacy OS where possible | Windows 11 x64 host plus legacy test matrix | Four modern-host builds passed; legacy OS rows are externally blocked | IN PROGRESS |
| T9 | Exercise CLI restore-retry recovery after repeated failures | Test-only Full build and `tests/RestoreRetry.ps1` | Three injected restore failures, a second cancellation during retry, eventual exit, and owner release passed; report in `build/restore-test/test-output/restore-retry-report.json` | VERIFIED |
| CI1 | Build Lite and Full for x86 and x64 in GitHub Actions | `.github/workflows/windows.yml` | Hosted tag run 52756155929 built all four edition/architecture targets | VERIFIED |
| CI2 | Include compiler warnings, static analysis, and automated tests in CI | Workflow configure/build and CTest steps | Hosted tag run 52756155929 passed static analysis, smoke, and restore-retry checks | VERIFIED |
| CI3 | Validate PE/dependencies, report sizes/hashes, package and upload artifacts | Workflow and package script | Hosted tag run 52756155929 uploaded the verified release bundle | VERIFIED |
| CI4 | Pin CI compiler and record build tool versions | CMake 4.5.2, Ninja 1.13.2, LLVM 23.1.7; build manifest records compiler/linker/SDK | Hosted run checked pinned versions; local build records Clang 23.0.0git, LLD 23.0.0, SDK 10.0.26100.0 | VERIFIED |
| CI5 | Verify hosted workflow output | GitHub Actions run | [v1.0.0 workflow run 52756155929](https://github.com/richie-rich90454/KeepScreenOn/actions/runs/52756155929) passed | VERIFIED |
| P1 | Write an immediate product/value introduction and edition comparison | README | README opening and Lite/Full table | VERIFIED |
| P2 | Document downloads, architecture choice, compatibility, usage, CLI, performance, build, security, FAQ, contributing, and license | README plus linked reports | `README.md`, `COMPATIBILITY.md`, `BASELINE.md`, `VERIFICATION.md` | VERIFIED |
| P3 | Maintain community standards, issue/PR templates, changelog, and release notes | `.github/ISSUE_TEMPLATE/bug_report.md`, `.github/ISSUE_TEMPLATE/feature_request.md`, `.github/ISSUE_TEMPLATE/custom.md`, `.github/PULL_REQUEST_TEMPLATE.md`, `.github/PULL_REQUEST_TEMPLATE/*.md`, `CODE_OF_CONDUCT.md`, `SECURITY.md`, `CHANGELOG.md`, `RELEASE_NOTES.md` | Updated templates and community files are present; repository-host rendering remains unverified | IMPLEMENTED |
| P4 | Create optimized app icon, screenshots, social preview, and demo GIF | `assets/`, `demo.gif` | Full icon PE resource; authentic Off/On window captures; assets inspected | VERIFIED |
| P5 | Use relevant search terms and provide discoverability guidance | README and `DISTRIBUTION_BLOCKERS.md` | Natural Windows keep-awake/sleep/portable/Win32/legacy terms and topic suggestions | IMPLEMENTED |
| P6 | Update repository About/topics/social preview and website field | GitHub repository settings | Social preview is prepared; About/topics/social preview settings have not been changed | IN PROGRESS |
| P7 | Add site metadata only if an associated site exists | No project website in checkout | `DISTRIBUTION_BLOCKERS.md` records no site to update | VERIFIED |
| P8 | Study successful lightweight utility presentation and identify honest differentiation | PowerToys Awake comparison in README | Official PowerToys documentation cited; dedicated portable Lite/Full use case documented | VERIFIED |
| P9 | Avoid engagement manipulation and unsupported claims | README/release wording | No fabricated compatibility, benchmarks, download URLs, or engagement claims | VERIFIED |
| S1 | Document security scope and vulnerability contact | `SECURITY.md` | Local-only behavior, process access, no network/elevation/power-plan writes documented | IMPLEMENTED |
| W1 | Confirm distinct WinGet package identifier availability | Requires working WinGet CLI/source search | Alias cannot start; IDs remain unconfirmed | BLOCKED BY EXTERNAL CONSTRAINT |
| W2 | Create Lite/Full manifests with valid URLs, versions, hashes, architecture, and portable behavior | Public v1.0.0 assets plus WinGet manifests | Release URLs and SHA-256 values exist; identifiers remain unconfirmed and no manifests are committed | BLOCKED BY EXTERNAL CONSTRAINT |
| W3 | Validate manifests against current WinGet schema and test install/upgrade/uninstall | Requires working `winget` and real manifests | `winget.exe` alias launch failed before startup | BLOCKED BY EXTERNAL CONSTRAINT |
| W4 | Submit manifests only with valid authorization and report approval state | External submission | No WinGet manifests have been submitted; the local WinGet alias failed before startup | BLOCKED BY EXTERNAL CONSTRAINT |
| RLS1 | Use semantic version and maintain changelog/release notes/build provenance | `VERSION` 1.0.2, CMake, CI manifest, and release docs | Four reproducible hashes and local tool versions recorded in `VERIFICATION.md` | VERIFIED |
| RLS2 | Package four executables and checksums with edition/compatibility/build notes and source archive | `tests/Package.ps1`; tag workflow creates all release assets | Local ZIP round trips passed; the public release contains all four editions/architectures, source, notes, manifest, PE report, and checksums | VERIFIED |
| RLS3 | Preserve history and publish a tag only after hosted build and test checks pass | Git history, annotated tag, and tag-triggered workflow | Tag `v1.0.0` points to `3c2b0d8`; hosted build and test checks passed before publication | VERIFIED |
| RLS4 | Publish a public release with four assets | Tag-triggered GitHub Actions release job | Public v1.0.0 release contains 14 assets, including all four executables and four portable ZIPs | VERIFIED |
| D1 | Delegate independent research/reviews while retaining one integration owner | Read-only compatibility, API, distribution, and review agents | Findings returned; C integration remained centralized | VERIFIED |
| D2 | Perform adversarial milestone review and correct valid findings | Independent source and documentation reviews | Restore retry is deterministically exercised; stale memory/GDI wording, templates, Lite resource-tool lookup, test-hook release safety, and G5 traceability findings were corrected; final source/docs reviews returned no actionable issue | VERIFIED |
| G1 | Pass architecture gate | A1–A8 | Shared C source, native GUI, compile-time exclusion, no CRT | VERIFIED |
| G2 | Pass Lite gate including strict memory ceiling | L1–L9 | Functionality/trim measured; x86 peak-working-set and x64 active working-set maxima still exceed the Original range | IN PROGRESS |
| G3 | Pass Full gate including real power and tray behavior | F1–F17, T2/T3/T6 | CLI/timer/process paths pass; real sleep/power and all tray actions not verified | IN PROGRESS |
| G4 | Pass compatibility gate including legacy runtime | C1–C22 | PE targets inspected; legacy runtime and physical power tests unavailable | IN PROGRESS |
| G5 | Pass verification gate with no open critical defects | T1–T9 | Local automated tests and deterministic restore retry injection pass; real OS power/restore/shutdown and legacy-runtime behavior remain open | IN PROGRESS |
| G6 | Pass distribution gate with four binaries, CI, manifests, and release artifacts | B1–B6, CI1–CI5, W1–W4, RLS1–RLS4 | Hosted CI and public release pass; WinGet identifiers/manifests remain open | IN PROGRESS |
| G7 | Pass public presentation gate | P1–P9, S1 | README and assets are published; repository metadata settings remain unfinished | IN PROGRESS |
