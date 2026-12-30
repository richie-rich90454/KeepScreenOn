# Changelog

## Unreleased

- Check the result of power-state requests before changing the visible state.
- Narrow the legacy fallback to the screen-saver active setting and report that limited behavior separately.
- Handle message-loop failure with a nonzero exit code.
- Record the original executable hashes, runtime measurements, and compatibility findings in `BASELINE.md`.
- Keep the original one-time working-set trim after an untrimmed measurement exceeded the recorded working-set ceiling.

## [Initial Release] – 2026-06-20

- Initial one-window native Win32 application.
- CRT-free build commands for x86 and x64 compilers.
- Dynamic lookup of `SetThreadExecutionState` with an older-OS fallback.
