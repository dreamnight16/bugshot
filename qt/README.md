# BugShot Qt technical reference

C++20 / Qt 6 implementation of BugShot. The Windows GUI and the `bugshot_mcp` server share `bugshot_core`; capture and annotation stay in the document layer, the view transform stays in the canvas.

![BugShot main window at 1440x900](docs/screenshots/dndl4/editor-paper-1440.png)

Release build, logical 1440x900, 125% display scaling (PNG 1800x1125). Terminal theme: [1440x900](docs/screenshots/dndl4/editor-terminal-1440.png). Compact layout: [1024x720](docs/screenshots/dndl4/editor-paper-compact.png). Session library: [1440x900](docs/screenshots/dndl4/library-paper-1440.png).

Before the DNDL 4.0 migration, captured from the same 1440x900 / 125% setup: [paper](docs/screenshots/dndl4/before-paper-1440.png), [terminal](docs/screenshots/dndl4/before-terminal-1440.png), [compact 1024x720](docs/screenshots/dndl4/before-paper-compact.png).

## Scope

- Display, region, and window capture.
- Pin, arrow, rectangle, freehand, and opaque redaction marks; undo and redo.
- Wheel zoom anchored at the pointer, 10%-800%; middle-drag or Space+left-drag pan; Ctrl+0 fit, Ctrl+1 100%, Ctrl+= / Ctrl+- stepped zoom.
- Session save/open, library, corrupt-entry detection, and deletion with confirmation.
- UI Automation snapshot of the foreground window, stored in the session and Markdown report.
- PNG, Markdown, and JSON export.
- DNDL 4.0 paper and terminal themes: dark command header, 200px tool rail, zero radius, three font roles (Noto Sans SC, Saira, IBM Plex Mono), 24/30/36/44/48 control heights.
- System tray, close-to-tray, single-instance handoff.
- Read-only MCP server over stdio.

Not implemented: auto-update, non-English interface.

## Interface model

| Surface | Object | Actions | Geometry |
|---|---|---|---|
| Top bar | Command set | CAPTURE, REGION, WINDOW, UIA, undo, redo, SAVE, OPEN, LIBRARY, EXPORT, THEME | 56px high, 30px buttons |
| Tool rail | Mark tool | V, A, R, F, P, X or click | 200px wide, 176x36px buttons |
| Canvas | Capture and marks | drag to draw, wheel zoom, middle/Space pan, Delete removes selection | 24px inset, 32px square grid, 1px image edge, no image shadow |
| Inspector | Selected mark or document | note edit, COPY MARKDOWN, EXPORT BUNDLE | 320px wide, 16px inset, 36px export button |
| Session library | Saved session | arrows select, Enter opens, Delete confirms, REFRESH, BACK | 36px footer, 30px buttons, 320px detail |

Selecting a tool changes the canvas pointer action. Selecting a mark feeds all four inspector sections. Save and export consume the document the canvas edited. The layout keeps these surfaces separate; DNDL supplies tokens and component rules.

## Tokens

CMake reads `dist/qt/dndl4_tokens.h` from a sibling `dreamnight-design` checkout and fails at configure time when the header is missing. The fixed layer is `dreamnight-design` branch `dndl-4.0` at commit `44ae52b` (`dndl4::kVersion` is `4.0.0-alpha.1`; 215 tokens, paper and ink values). `ui/dndl_style.cpp` is the only translation unit that reads token values. It resolves colour, size, font stack, focus, and font-size tokens by name through `dndl4::paper()` and `dndl4::ink()`, then builds one QSS template per theme. The header is not copied into this repository and no token value is edited here. The window, canvas, icons, and capture overlay consume that layer.

The synthetic demo image and annotation colours use literal pixels. They are captured content, not interface chrome.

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

Built with Qt 6.11.1, GCC 16.1.0, CMake 4.3.4, Ninja 1.12.1. Qt `uic` is unused, so `AUTOUIC` is off. `AUTOMOC` is off; CMake runs `moc` through custom commands and compiles the generated files. The bundled fonts are compiled into the executable through `qt/assets/fonts.qrc`; no runtime font deployment step is needed.

Run `qt/build/bugshot_qt.exe` to capture the desktop. `--demo`, `--size WxH`, `--screenshot <path>`, `--no-tray`, `--view fit|<percent>`, `--pan X,Y`, `--library`, and `--theme terminal` support review runs.

## Capture

`captureDesktop()` enumerates monitors with `EnumDisplayMonitors`, copies the virtual desktop into a 32-bit DIB with `BitBlt(..., SRCCOPY | CAPTUREBLT)`, then slices each monitor's physical rectangle.

Region capture opens one frameless overlay per monitor. The drag rectangle is converted from logical to physical pixels on that monitor, cropped from the captured slice, and returned with the physical rectangle. The overlay does not scale the screenshot.

Window capture lists visible, non-minimized, non-cloaked top-level windows with a title and non-empty rectangle. The selected `HWND` is captured on a worker thread. `captureWindow()` prefers `DwmGetWindowAttribute(DWMWA_EXTENDED_FRAME_BOUNDS)`, calls `PrintWindow(PW_RENDERFULLCONTENT)`, retries without the flag when the surface is blank, then falls back to `BitBlt` from the window DC. A failed capture keeps the current document.

## UI Automation

`UIA` waits three seconds for the target window to gain focus, then walks the foreground window's Control View tree through `CUIAutomation`. The tree is capped at depth 4 and 200 nodes. The inspector reports node count, elapsed time, and truncation. The snapshot is written to `session.json` under `automation` and appended to the Markdown report. It is a point-in-time snapshot, not a live subscription. COM is initialized per probe with `CoInitializeEx(COINIT_APARTMENTTHREADED)`.

## Sessions

Bundles live under `%APPDATA%\DreamNight\Bugshot\sessions\<timestamp>\` with `session.json` and `capture.png`. Saves use `QSaveFile`. Loads validate that `imageFile` stays inside the session directory and that the PNG hash matches the manifest.

The library lists direct child folders of the sessions root. Rows show source, capture time, image size, and mark count. A folder with a missing, oversized, or invalid manifest, bad schema version, escaping image path, or unreadable image header is marked corrupt and cannot be opened or deleted. Deletion refuses the root, paths outside it, lexical traversal, non-direct absolute paths, and symbolic links.

Redactions are opaque quads drawn into the exported PNG. The editable session keeps the original pixels and the redaction geometry.

## MCP server

`bugshot_mcp` exposes saved sessions over JSON-RPC 2.0 on stdin/stdout. The GUI does not start it and it opens no port.

- `list_sessions` returns metadata.
- `read_session` validates the manifest and image path, then reports byte size, file SHA-256, declared and computed pixel SHA-256, and whether they match.
- `read_annotations` returns annotations.

Unknown tools, absolute or parent-relative image paths, symlinks, and junctions are rejected. Input is limited to 1 MiB per message and handled sequentially. stdout carries protocol objects only; stderr carries the startup line. The server has no capture, write, delete, or export tool.

```bash
qt/build/bugshot_mcp.exe --sessions-dir <directory>
```

## Packaging

`qt/scripts/package-windows.ps1` installs the Release build into `qt/dist/Bugshot`, runs `windeployqt`, walks PE imports with `objdump -p`, and copies the non-Qt runtime (MinGW, ICU, glib, harfbuzz) next to the executable. The result is `qt/dist/Bugshot-1.2.0-win64-portable.zip`. Pass `-RuntimeFrom <dir>` when `windeployqt` cannot start.

`qt/installer/package-installer.ps1` stages the portable files with `LICENSE.txt`, `THIRD-PARTY-NOTICES.txt`, Qt runtime licenses, and the bundled font OFL texts, then compiles `qt/dist/Bugshot-1.2.1-win64-setup.exe` with NSIS. `makensis` must be on `PATH` or passed with `-Makensis`.

The installer is per-user: no elevation, `%LOCALAPPDATA%\Programs\Bugshot`, a Bugshot Start Menu folder, and an uninstall entry under `HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\BugshotQt`. The `.onInit` guard refuses install and uninstall while `bugshot_qt.exe` runs (silent exit 2). `uninstall.exe /S _?=$INSTDIR` propagates exit 2 and leaves `uninstall.exe` behind. On upgrade, a directory that already contains `bugshot_qt.exe` is replaced, so files removed from the package do not survive. A fresh install leaves unrelated files in a non-empty target directory alone. Session data under `%APPDATA%\DreamNight\Bugshot` survives install, upgrade, and uninstall.

Release artifacts below were built and verified before the DNDL 4.0 migration; the published 1.2.1 installer still ships the DNDL 3.0 interface. The DNDL 4.0 tree builds and passes the tests listed above, but no DNDL 4.0 installer or portable package has been built or published.

| Artifact | Bytes | SHA-256 |
|---|---|---|
| `Bugshot-1.2.1-win64-setup.exe` | 23,619,055 | `2765A68226B04344BA6C93B8EAF3A97E1DE6C071EAE555FCA6ADF24EBC1D6E2C` |
| `Bugshot-1.2.0-win64-portable.zip` | 34,456,792 | `2D0D84C62A6DC16794EDD884A85DD7FAEF371E65B30A9EFA15E7D39FCDCF5323` |

The portable application binary is unchanged from 1.2.0. Installer payload: 118 files, 85,912,346 bytes. The built `bugshot_qt.exe` is 85,353,316 bytes in the portable folder and has SHA-256 `C22F7DAAD8D47583AB6BD4565303CFA2A2E8A36997A6209C07457D4A197A3DCC`.

On one Windows 11 machine at 125% scaling: a clean silent install to a custom `/D` directory exited 0 and produced 119 files (86,072,501 bytes); a default-location install exited 0, wrote the HKCU `BugshotQt` entry with `DisplayVersion 1.2.1`, and created the Start Menu folder; upgrading 1.2.0 with an extra file in the install directory exited 0, produced 119 files, and removed the extra file; a fresh install into a non-empty directory without `bugshot_qt.exe` kept the unrelated file; a running `bugshot_qt.exe` made silent install exit 2 without stopping the app; silent uninstall removed the install directory, Start Menu folder, and registry key. System-wide install, code signing, and other Windows versions remain unverified.

## Tests

`ctest` runs one wrapper over four Qt Test executables with the offscreen platform plugin.

- `BugshotTests`: geometry, viewport round trips, hit testing, undo/redo, opaque redaction, session round trip, UI Automation snapshot and live probe, manifest tamper and path escape rejection, bundle artifacts, real desktop capture, physical-pixel region cropping, save from the main window, window enumeration and capture, asynchronous window-capture runner, DNDL 4.0 token values, themes, bundled font roles, focus ring, QSS, shortcuts, tray menu, close policy, restore, fallback, zoom/pan transform and clamp edges, 200% mark with undo/redo, session sorting with corrupt entries, library confirmation and cancellation, traversal and symlink rejection, and opening a selected session.
- `WindowCaptureTests`: window capture paths.
- `CaptureResourceTests`: 6 warmup captures, then 80 measured iterations for the virtual desktop and region, and 80 for a native window; checks image size and `GetGuiResources` growth above 8 objects.
- `McpStdioTests`: real subprocess exchanges, unknown tools, corrupt and tampered sessions, path escapes, and junctions.

Verified on 2026-12-20 from commit `0b705b9` (Windows, 2560x1600 at 125% scaling) with Qt 6.11.1, GCC 16.1.0, CMake 4.3.4, and Ninja 1.12.1: the Release configure and build succeeded, `ctest` passed 1/1 (100%), and the Qt Test executables reported 50 entries, 0 failed, 0 skipped. The capture handle check covers GDI and USER counts on one desktop session, not GPU resources.

## Known limits

- Mixed-DPI multi-monitor desks are untested.
- GDI capture can return black frames for protected or hardware-accelerated content.
- The overlay may not cover exclusive fullscreen applications.
- `PrintWindow` is synchronous and cannot be cancelled; a stalled target can keep its capture worker alive until the call returns.
- The WINDOW menu lists visible, titled top-level windows only.
- UI Automation reads only the current foreground window once.
- The interface is English-only; auto-update is not implemented.
- The installer is unsigned and per-user. System-wide install, code signing, and other Windows versions are unverified.
- Upgrading replaces the install directory, so files placed there are deleted. Keep user files outside it.
- Theme selection is not persisted across runs.
- Wheel, middle-drag, Space+left-drag, and touchpad gestures were not exercised as real input; tests and `--view`/`--pan` cover the transform.
- Tray screenshots are not committed. Real mouse clicks on tray menu items were not automated; UI Automation invocation was exercised.
- The single-instance local socket is per-user and unauthenticated.
- No crash reporting or telemetry.
- In the fixed layer, paper `--dndl-focus` against `--dndl-canvas` measures 2.95:1, just below the 3.0:1 focus indicator target. The interface does not place focusable controls directly on canvas; focusable controls sit on surface, surface-raised, or the header background, where tested pairs pass. The fixed-layer value is not edited here.
- The interface is single-density; Qt scales it with the display. No compact touch density is defined.

## Fonts

Three DNDL 4.0 font roles are resolved from token stacks in `ui/dndl_style.cpp`:

- Display (Saira, then Noto Sans SC): `Saira-Regular`, `Saira-SemiBold`, `Saira-Bold`, and `Saira-ExtraBold` are bundled. They are static instances of the fixed-layer `saira-var.ttf` at weight 400/600/700/800, width 100, because the variable font's default instance is Thin. `narrowFont` maps to the display role; DNDL 4.0 defines no separate narrow role.
- Sans (Noto Sans SC, PingFang SC, HarmonyOS Sans SC, Microsoft YaHei): resolved from installed system families, preferring Noto Sans SC. No Noto Sans SC file is bundled because the fixed layer ships it as WOFF2, which Qt does not load as a font file.
- Mono (IBM Plex Mono, Cascadia Mono, Consolas, Liberation Mono): `IBMPlexMono-Regular.ttf` is bundled, converted from the fixed-layer `plex-mono.woff2` with its glyph set unchanged.

The bundled files are registered once through `qt/assets/fonts.qrc` and `QFontDatabase::addApplicationFont`. Their SIL Open Font License texts ship beside them as `qt/assets/fonts/Saira-OFL.txt` and `qt/assets/fonts/IBMPlexMono-OFL.txt`. If a stack family is missing, resolution picks the next installed family; the final fallback is the platform default for that role.
