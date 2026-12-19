[English](README.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-Hant.md) · [日本語](README.ja.md)

# BugShot

Windows desktop tool for capturing UI issues. Capture a display, region, or window; add marks and notes; export PNG, Markdown, and JSON.

![BugShot main window](qt/docs/screenshots/dndl4/editor-paper-1440.png)

Release build at 1440x900 logical, 125% display scaling (PNG 1800x1125). Terminal theme: [1440x900](qt/docs/screenshots/dndl4/editor-terminal-1440.png). Compact layout: [1024x720](qt/docs/screenshots/dndl4/editor-paper-compact.png). Session library: [1440x900](qt/docs/screenshots/dndl4/library-paper-1440.png).

## Features

- Display, region, and window capture.
- Pin, arrow, rectangle, freehand, and opaque redaction marks; undo and redo.
- UI Automation snapshot of the foreground window, stored with the session and Markdown report.
- Session save and open, plus a library that lists capture time, image size, and mark count.
- Export annotated PNG, Markdown report, and JSON session.
- DNDL 4.0 paper and terminal themes: dark command header, 200px tool rail, zero radius, three font roles (Noto Sans SC, Saira, IBM Plex Mono), 24/30/36/44/48 control heights.
- System tray, close-to-tray, and single-instance handoff.
- Read-only MCP server over stdio.

## Requirements

- Windows 10 or 11, x64.
- Source build: MSYS2 UCRT64 with GCC, CMake, Ninja, and Qt 6.11.
- The DNDL 4.0 Qt token header (215 tokens) from [dreamnight-design](https://github.com/dreamnight16/dreamnight-design) at configure time.

## Install

Download [`Bugshot-1.2.1-win64-setup.exe`](https://github.com/dreamnight16/bugshot/releases/download/qt-v1.2.1/Bugshot-1.2.1-win64-setup.exe) from [Releases](https://github.com/dreamnight16/bugshot/releases). The installer is per-user, writes to `%LOCALAPPDATA%\Programs\Bugshot`, and needs no elevation. It is unsigned, so Windows SmartScreen may warn.

The published 1.2.1 installer predates the DNDL 4.0 migration and still uses the earlier interface. Build from source for the DNDL 4.0 interface.

Silent install: `setup.exe /S`. Silent uninstall: `uninstall.exe /S`.

## Build

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base}
export PATH="$MSYSTEM_PREFIX/bin:$PATH"
cmake -S qt -B qt/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$MSYSTEM_PREFIX" \
  -DBUGSHOT_DNDL_QT_DIR="$PWD/../dreamnight-design/dist/qt"
cmake --build qt/build --parallel
ctest --test-dir qt/build --output-on-failure
```

Portable package: `qt/scripts/package-windows.ps1`. Installer: `qt/installer/package-installer.ps1`. Both accept `-RuntimeFrom <dir>` when `windeployqt` cannot start.

## Usage

| Shortcut | Action |
|---|---|
| Ctrl+Shift+1 | Capture display under the cursor |
| Ctrl+Shift+2 | Capture region |
| V / A / R / F / P / X | Select / arrow / rectangle / freehand / pin / redaction |
| Ctrl+Z, Ctrl+Y | Undo, redo |
| Ctrl+0, Ctrl+1, Ctrl+=, Ctrl+- | Fit, 100%, zoom in, zoom out |
| Ctrl+L | Session library |
| Ctrl+S, Ctrl+O | Save session, open latest session |
| Ctrl+Shift+E | Export bundle |
| Delete | Remove the selected mark |
| Esc | Leave the session library, close popups, cancel region capture |

Window capture and the UI Automation probe are started from the `WINDOW` and `UIA` buttons; they have no keyboard shortcuts.

`--demo` loads a synthetic capture. `--size 1440x900` sets the window size. `--screenshot <path>` writes a PNG and exits. `--library` opens the session library. `--theme terminal` starts in the terminal theme.

## MCP server

`qt/build/bugshot_mcp.exe --sessions-dir <directory>` serves saved sessions over JSON-RPC 2.0 on stdin/stdout. It is read-only and opens no port. Tools: `list_sessions`, `read_session`, `read_annotations`.

## Limits

- Mixed-DPI multi-monitor desks are untested.
- GDI capture can return black frames for protected or hardware-accelerated content.
- The overlay may not cover exclusive fullscreen applications.
- UI Automation reads the foreground window once, capped at depth 4 and 200 nodes.
- The installer is unsigned and per-user. System-wide install, code signing, and other Windows versions are unverified.
- The interface is English-only. Auto-update is not implemented.
- There is no crash reporting or telemetry.

## Documentation

- [Technical reference](qt/README.md)
- [Changelog](CHANGELOG.md)
- [Contributing](CONTRIBUTING.md)
- [Security](SECURITY.md)

## License

MIT. See [LICENSE](LICENSE).
