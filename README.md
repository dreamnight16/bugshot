[English](README.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-Hant.md) · [日本語](README.ja.md)

---

# BugShot

[![CI](https://github.com/dreamnight16/bugshot/actions/workflows/ci.yml/badge.svg)](https://github.com/dreamnight16/bugshot/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

**UI issue capture tool.** Capture the screen, mark the spot, add a note, and export the report.

## Workflow

A plain screenshot often loses the coordinates and context needed to reproduce an issue. BugShot keeps the image, coordinates, notes, and UI element details together. Use the optional local MCP server when another tool needs to read the current session.

## Features

- **3 capture modes** — Fullscreen (`Ctrl+Shift+P`), Region (`Ctrl+Shift+R`), Window (`Ctrl+Shift+W`)
- **4 annotation tools** — Pin markers, arrows, rectangles, freehand drawing
- **Undo/redo** — Keep up to 50 history steps
- **Zoom & pan** — Scroll to zoom; Shift+drag to pan
- **MCP Server (Electron)** — Optional local JSON-RPC + SSE endpoint for external tools
- **Export** — Markdown report, annotated PNG, and JSON session data
- **UIA integration** — Read the Windows UI element name, type, class, and ancestry at each pin
- **i18n** — English, 简体中文, 繁體中文, 日本語
- **System tray** — Keep BugShot running from the tray
- **Auto-update** — Check GitHub Releases for updates

These are the features of the Electron edition (v1.1.x), the current stable release.

## Native Qt preview

`qt/` is a C++20 / Qt 6 rewrite of the desktop app. It is a working vertical slice, not a replacement for the Electron release: the Electron edition stays the stable build while the Qt tree grows its native capture and editing path.

![Bugshot Qt main window](qt/docs/qt-dndl-1440.png)

*Release build, logical window 1440x900 at 125% display scaling; the PNG is 1800x1125.*

View states: [fit](qt/docs/qt-view-fit-1440.png), [100%](qt/docs/qt-view-100-1440.png), [200%](qt/docs/qt-view-200-1440.png), and [100% panned](qt/docs/qt-view-pan-1440.png). All four are 1800x1125 PNGs from the same build.

Session library: [1440x900](qt/docs/qt-library-1440.png) and [980x640](qt/docs/qt-library-980.png). Both come from the same Release build and show three sessions saved through the GUI.

Implemented: capture the display under the cursor; drag a region on any connected display; capture a visible top-level window from the WINDOW menu; arrow, rectangle, freehand, numbered pin, and opaque redaction marks; undo/redo; save and reopen the latest session; export PNG + Markdown + JSON; UI Automation snapshot of the foreground window stored in the session and Markdown report; DNDL 3.0 interface built from token roles; system tray menu with Show/Hide, Capture, Region, and Quit; close-to-tray while the tray is available; a single-instance handoff that restores the running window; wheel zoom anchored at the pointer between 10% and 800%; middle-drag or Space+left-drag pan; Ctrl+0 fit, Ctrl+1 100%, and Ctrl+= / Ctrl+- stepped zoom; a session library (LIBRARY or Ctrl+L) that lists saved sessions with capture time, image size, and mark count and opens the selected one.

The Qt shell follows the DNDL 3.0 object chain: the selected mark tool decides what the canvas draws, the selected mark feeds all four inspector sections, and the command, history, and session groups act on the same document. The 62px command bar, 84px tool rail, canvas, and 320px inspector are separate object surfaces rather than a generic dashboard. `qt/README.md` records the surface-by-surface object table. Colors, fonts, spacing, and shape radii come from `dreamnight-design/dist/qt/dndl_tokens.h` at configure time; the synthetic demo image keeps literal pixels because it stands in for captured content. The canvas keeps its view transform separate from the document, so hit testing and drawing use the same image-to-widget mapping as painting and export reads document pixels. Canvas chips and the footer report the live percentage with FIT or MANUAL. The LIBRARY page reads session entries rather than document objects: the selected row drives the detail panel and its open/delete actions, and BACK returns to the same canvas.

The Qt tree also builds `bugshot_mcp`, a read-only MCP server over stdin/stdout. It speaks JSON-RPC 2.0, is not started by the GUI, and does not listen on a port. `list_sessions` returns session metadata, `read_session` validates the manifest and image path and reports byte counts and SHA-256 hashes, and `read_annotations` returns annotations. Unknown tools, absolute or parent-relative image paths, symlinks, and junctions are rejected; stdout carries protocol messages only and stderr carries the startup line. Messages are capped at 1 MiB and handled sequentially. Run `qt/build/bugshot_mcp.exe --sessions-dir <directory>`; without the flag it uses the Qt sessions directory. The server has no capture, write, or export tools.

On Windows the GUI creates a system tray icon. Its menu exposes Show/Hide, Capture, Region, and Quit. Closing the window hides it while the tray is available; Quit closes the window and exits the process. A second launch with the same per-user instance name sends a `show` request to the running instance and exits 0. `--no-tray` disables the icon and the handshake, so closing exits; `--screenshot` also skips the tray. If the platform reports no system tray, closing exits normally. A real run confirmed that `WM_CLOSE` hid the window while the process stayed alive, and that a second `--demo` launch exited 0 after the original window became visible again. No tray screenshot is committed. The menu was opened in a real run and its Show, Capture, Region, and Quit items were read through UI Automation; invoking Quit ended the process. QtTest covers the menu actions and the close policy. A real mouse click on the menu items was not automated.

The session library lists the direct child folders of the per-user sessions directory. Each row shows the source, capture time, image size, and mark count; an empty directory gets an explicit empty state. A folder with a missing, oversized, or invalid `session.json`, a bad schema version, an escaping image path, or an unreadable image header is marked CORRUPT and cannot be opened or deleted. OPEN loads the selected manifest and image into the editor and clears undo history. Delete requires a second confirmation that names the session and states the removal is permanent; the store refuses the root itself, paths outside it, lexical traversal such as `newer/../older`, non-direct absolute paths, and symbolic links. Arrow keys select, Enter opens, Delete starts the confirmation, and Escape cancels or returns to the canvas. `--library` opens the page after startup for review screenshots.

Not implemented yet: auto-update. The Qt interface is English-only for now.

### Build (Windows, MSYS2 UCRT64)

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base}
export PATH="$MSYSTEM_PREFIX/bin:$PATH"
cmake -S qt -B qt/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(cygpath -m "$MSYSTEM_PREFIX")" \
  -DBUGSHOT_DNDL_QT_DIR="$(cygpath -m "$PWD/../dreamnight-design/dist/qt")"
cmake --build qt/build --parallel
ctest --test-dir qt/build --output-on-failure
```

To build a portable folder and zip (Qt DLLs, plugins, and the MinGW/ICU runtime closure), run `qt/scripts/package-windows.ps1` from a shell with the MSYS2 prefix on `PATH`. The script writes `qt/dist/Bugshot/` and `qt/dist/Bugshot-0.1.0-win64-portable.zip`. The checked package contained 118 files, 85,912,346 bytes extracted, and 34,456,843 bytes zipped. It was started with `PATH` limited to `C:\Windows\system32;C:\Windows`; `--demo --screenshot` exited 0 and wrote an 1800x1125 PNG (1440x900 logical at 125%).

The Qt tree also builds a per-user Windows installer with `qt/installer/package-installer.ps1`. It stages the portable files with Qt, MinGW, ICU, and font licenses, then compiles `qt/dist/Bugshot-0.1.0-win64-setup.exe` with NSIS; `makensis` must be on `PATH` or passed with `-Makensis`. The checked installer is 23,513,024 bytes (SHA-256 `AF6ED34F149459A36F24BF620E75D7CD54677272A5D35F19B6D3BB1C715F019F`) and installs 119 files (85,969,363 bytes); a clean silent install into a `/D` target exited 0 and produced that tree. An upgrade over the previous 0.1.0 install also exited 0 and replaced the executable, and silent uninstall exited 0 and removed the install directory. A default-location silent install (no `/D`) also exited 0, wrote the HKCU uninstall entry, and created the Start Menu folder with the app and uninstaller shortcuts; the running-app guard made silent install and `uninstall.exe /S _?=$INSTDIR` exit 2 without touching the executable; silent uninstall removed the directory, shortcuts, and registry key, and a reinstall produced 119 files (85,969,363 bytes). System-wide install, code signing, other Windows versions, and stale-file cleanup on upgrade remain unverified. It leaves `%APPDATA%\DreamNight\Bugshot` alone. The installer is unsigned, so SmartScreen may warn.

`--demo` loads a synthetic capture; `--size 1440x900` sets the window size; `--screenshot <path>` writes the window to a PNG and exits; `--no-tray` keeps the process out of the tray and makes closing exit. `--view fit|<percent>` and `--pan X,Y` set the canvas view for screenshots; the percent form is clamped to 10-800; `--library` opens the saved-session library after startup. Tests cover geometry, undo/redo, opaque redaction, session validation, bundle output, a real desktop capture, physical-pixel region cropping, UI Automation snapshot round-trip plus a live probe, the asynchronous window-capture runner, repeated capture handle checks (80 measured iterations after 6 warmups, GDI/USER growth at most 8), DNDL token values, registered shortcuts and accessible tool names, tray menu and close/restore/fallback behavior, the anchored zoom/pan transform with its clamp edges, a mark drawn at 200% with undo/redo, session sorting with corrupt entries, library confirmation and cancellation of deletion, traversal and symlink rejection, opening a selected session into the editor, and the MCP stdio server (real subprocess exchanges, unknown tools, corrupt and tampered sessions, path escapes, and junctions). Headless runs use the offscreen platform plugin. The four Qt Test suites all passed in the final run: 50 QtTest entries, 0 failed, 0 skipped, and `ctest` reported 100% tests passed (exit 0).

Known limits: mixed-DPI multi-monitor hardware has not been exercised; GDI capture can return black frames for protected or hardware-accelerated content; the overlay is a normal top-level window and may not cover exclusive fullscreen apps; `PrintWindow` is synchronous and cannot be cancelled, so a target that stops responding may keep its capture worker alive after the window closes. The WINDOW menu lists visible, titled top-level windows only. The Qt MCP server is read-only and uses stdio only, so it has no authentication; it is not a replacement for the Electron HTTP/SSE server. The DNDL interface was checked at 1440x900, 1280x820, and the 980x640 minimum on one 125% display; other scale factors, mixed-DPI desks, and a screen-reader pass remain unverified. The capture handle test samples GDI and USER counts only; it does not cover GPU resources or prove the absence of other leaks. DNDL motion tokens are unused because the Qt shell has no animated transition. The Windows installer is unsigned and per-user. Install, upgrade-over, uninstall, and reinstall were verified on one Windows 11 machine in both a custom `/D` directory and the default `%LOCALAPPDATA%` location; the default run verified the HKCU uninstall entry, Start Menu shortcuts and cleanup, and the running-app guard. System-wide install, code signing, other Windows versions, and stale-file cleanup on upgrade remain unverified. Tray screenshots are not committed, and real mouse clicks on the tray menu (including Quit) were not automated; the UI Automation invocation path was exercised. A second-instance request is unauthenticated on the per-user local socket. Explorer restart with a live tray icon and tray behavior on other desktop shells were not tested. The zoom/pan view was verified through `--view`/`--pan` screenshots and QtTest; real wheel, middle-drag, Space+left-drag, and touchpad input were not automated. The session library has one root, the per-user sessions directory; corrupt detection reads the manifest and image header/dimensions rather than the full PNG or every annotation. Deletion is permanent, limited to one direct child, and does not lock against another process editing the same folder. QtTest drives the confirmation panel; a real mouse click through it was not automated.

## Quick Start

### Download

Download the latest installer from [Releases](https://github.com/dreamnight16/bugshot/releases).

The installer linked from Releases is the Electron edition; the Qt preview's local installer is built from source as described above.

| Platform | Package |
|----------|---------|
| Windows  | `.exe` (NSIS installer) |
| macOS    | `.dmg` |
| Linux    | `.AppImage` |

### Build from Source

```bash
git clone https://github.com/dreamnight16/bugshot
cd bugshot
npm install
npm run dev      # Start in development mode
npm run build    # Production build
npm run dist     # Package installer
```

**Requirements:** Node.js ≥ 20, npm ≥ 10

## Usage

### Keyboard Shortcuts

| Global Shortcut | Action |
|----------------|--------|
| `Ctrl+Shift+P` | Capture full screen |
| `Ctrl+Shift+R` | Capture region |
| `Ctrl+Shift+W` | Capture window |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / Redo |

| In-App Shortcut | Action |
|----------------|--------|
| `P` / `A` / `R` / `F` | Switch tool: Pin / Arrow / Rect / Freehand |
| `Esc` | Deselect all |
| Scroll | Zoom in/out |
| Shift + Drag | Pan |

### Tools

- **Pin** — Place a numbered marker. Click to add a comment. Drag to reposition.
- **Arrow** — Draw an arrow from one point to another.
- **Rectangle** — Draw a dashed rectangle to highlight a region.
- **Freehand** — Draw freely for custom highlights.

### Export Formats

- **Copy (Markdown)** — Coordinates, notes, cropped regions, colors, and the UIA element tree. Paste it into an issue or review.
- **Screenshot (PNG)** — Save the annotated image.
- **JSON** — Save structured session data.

## MCP Protocol

BugShot runs an optional local MCP-compatible JSON-RPC server at `http://127.0.0.1:3846`.

The server creates a fresh bearer token on every launch. The token is printed in
the BugShot log as `MCP server auth token: Bearer ...`; copy it into the
`Authorization` header for every `/mcp` and `/sse` request. The server remains
loopback-only and rejects requests with a non-loopback `Host` header.

### Tools

| Tool | Description |
|------|-------------|
| `list_annotations` | List all active annotation pins and drawings |
| `get_screenshot` | Get current screenshot metadata |
| `resolve_annotation` | Mark an annotation as resolved (removes from list) |
| `get_context` | Get structured Markdown context for a person or external tool |

### Quick Test

```bash
# Replace this with the token printed in the BugShot log.
TOKEN="paste-token-here"

curl -s http://127.0.0.1:3846/mcp \
  -H "Authorization: Bearer $TOKEN" \
  -H "Content-Type: application/json" \
  -d '{"method":"tools/list","id":1}'

curl -s http://127.0.0.1:3846/mcp \
  -H "Authorization: Bearer $TOKEN" \
  -H "Content-Type: application/json" \
  -d '{"method":"tools/call","id":2,"params":{"name":"list_annotations"}}'
```

### SSE (Server-Sent Events)

Subscribe to real-time session updates at `http://127.0.0.1:3846/sse` with the
same `Authorization: Bearer $TOKEN` header.

## Architecture

```
bugshot/
├── electron/              # Electron main process
│   ├── main.ts            # Window, IPC, shortcuts, tray
│   ├── preload.ts         # Context bridge API
│   ├── uia.ts             # Windows UIAutomation (PowerShell)
│   ├── updater.ts         # Auto-update via electron-updater
│   ├── logger.ts          # Structured logging
│   ├── mcp/               # MCP protocol server (modular)
│   │   ├── http-server.ts # HTTP bootstrap, routing, CORS
│   │   ├── handlers.ts    # Tool implementations
│   │   ├── sse.ts         # SSE connection management
│   │   └── types.ts       # Shared types
│   └── mcp-server.ts      # Re-export facade
├── src/                   # React renderer
│   ├── components/        # UI components
│   ├── hooks/             # Custom React hooks
│   ├── lib/               # Pure utility modules
│   ├── i18n/              # Internationalization
│   ├── context/           # React context + reducer
│   └── types/             # TypeScript type definitions
├── resources/             # Icons and images
└── .github/workflows/     # CI/CD pipeline
```

## Development

```bash
npm install

npm run dev

npm run typecheck

npm run lint

npm test
npm run test:watch

npm run build

npm run dist
```

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

MIT — see [LICENSE](LICENSE).

---

- [简体中文](README.zh-CN.md)
- [繁體中文](README.zh-Hant.md)
- [日本語](README.ja.md)
