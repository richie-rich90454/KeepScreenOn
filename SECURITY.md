# Security Policy

## Supported Versions

There is no versioned release yet. Security fixes are applied to the current
`main` branch. Older commits are not maintained.

| Version           | Supported          |
| ----------------- | ------------------ |
| Latest commit     | :white_check_mark: |
| Any prior commit  | :x:                |

## Reporting a Vulnerability

To report a suspected security vulnerability, please open a private advisory at  
[github.com/richie-rich90454/KeepScreenOn/security/advisories](https://github.com/richie-rich90454/KeepScreenOn/security/advisories)  
or send an email to [richard@richardsblogs.com](mailto:richard@richardsblogs.com).  
Expect an initial response within one week and a detailed assessment within
two weeks.

## What to Expect

- **Accepted vulnerabilities** – a patch will be prepared and included in the
  next commit. Credit will be given to the reporter unless anonymity is
  requested.
- **Declined reports** – a brief explanation will be provided, referencing the
  threat model of a locally‑run, no‑network, no‑data tool.

## Scope

The current source is a local GUI utility. It contains no network calls,
telemetry, account handling, or persistent configuration. It does not request
elevation or modify a power plan.

On systems that use the legacy fallback, the application changes the
screen-saver active setting while enabled and attempts to restore its previous
value on normal deactivation or close. Forced termination can bypass that
restoration. The fallback does not guarantee system-sleep prevention. These
limitations are documented in the README and baseline report.
