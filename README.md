[English](README.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-Hant.md) · [日本語](README.ja.md)

# BugShot

Windows desktop tool for capturing UI issues. Capture a display, region, or window; add marks and notes; export PNG, Markdown, and JSON.

![BugShot main window](qt/docs/qt-dndl-1440.png)

Release build at 1440x900 logical, 125% display scaling (PNG 1800x1125).

## Features

- Display, region, and window capture.
- Pin, arrow, rectangle, freehand, and opaque redaction marks; undo and redo.
- UI Automation snapshot of the foreground window, stored with the session and Markdown report.
- Session save and open, plus a library that lists capture time, image size, and mark count.
- Export annotated PNG, Markdown report, and JSON session.
- Paper and terminal themes from DNDL 3.0; zero radius, four font roles, 28/32/40/48 control heights.
- System tray, close-to-tray, and single-instance handoff.
- Read-only MCP server over stdio.

## Requirements

- Windows 10 or 11, x64.
- Source build: MSYS2 UCRT64 with GCC, CMake, Ninja, and Qt 6.11.
- The DNDL 3.0 Qt token header from [dreamnight-design](https://github.com/dreamnight16/dreamnight-design) at configure time.

## Install

Download `Bugshot-1.2.0-win64-setup.exe` from Releases. The installer is per-user, writes to `%LOCALAPPDATA%\Programs\Bugshot`, and needs no elevation. It is unsigned, so Windows SmartScreen may warn.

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
| Ctrl+Shift+P | Capture display under the cursor |
| Ctrl+Shift+R | Capture region |
| Ctrl+Shift+W | Capture window |
| P / A / R / F | Pin / arrow / rectangle / freehand |
| Ctrl+Z, Ctrl+Shift+Z | Undo, redo |
| Ctrl+0, Ctrl+1, Ctrl+=, Ctrl+- | Fit, 100%, zoom in, zoom out |
| Ctrl+L | Session library |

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
