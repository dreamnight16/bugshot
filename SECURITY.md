# Security Policy

## Reporting a vulnerability

Email [support@dreamnight.net.cn](mailto:support@dreamnight.net.cn). Do not open a public issue for an unfixed vulnerability. Expect a reply within 48 hours.

## Supported versions

| Version | Supported |
|---|---|
| 1.2.x | Yes |

## Properties

- The GUI runs locally and opens no network listener.
- `bugshot_mcp` is a separate read-only process. It speaks JSON-RPC 2.0 over stdin/stdout and opens no port.
- The MCP session reader rejects absolute paths, parent-relative paths, symlinks, and junctions outside the sessions root.
- Session loads validate the manifest and image path. Exports write only the selected bundle.
- The installer is per-user and requests no elevation. It writes to `%LOCALAPPDATA%\Programs\Bugshot`, the Start Menu, and `HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\BugshotQt`.
- There is no telemetry, crash reporting, or auto-update.
- Sessions under `%APPDATA%\DreamNight\Bugshot` are not removed by uninstall.

## Scope

Reports about the unsigned installer, SmartScreen warnings, or the absence of auto-update are known limits, not vulnerabilities. Capture of protected content can fail; that is a platform restriction.
