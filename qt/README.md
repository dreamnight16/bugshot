# Bugshot Qt

C++20 / Qt 6 implementation of Bugshot. This tree is a working vertical slice, developed alongside the Electron app at the repository root. The Electron edition remains the stable release; this one is where native capture and editing continue.

![Bugshot Qt main window at 1440x900](docs/qt-dndl-1440.png)

The image was captured from the Release build at a logical window size of 1440x900 with `--theme paper`. Windows display scaling was 125%, so the PNG is 1800x1125 pixels. The terminal theme uses the same layout: [1440x900 terminal](docs/qt-dndl-1440-terminal.png). Responsive checks: [1280x820](docs/qt-dndl-1280.png) and [980x640 minimum](docs/qt-dndl-980.png).

View checks: [fit](docs/qt-view-fit-1440.png), [100%](docs/qt-view-100-1440.png), [200%](docs/qt-view-200-1440.png), and [100% panned](docs/qt-view-pan-1440.png). Each was captured from the Release build with `--view` or `--pan` at a logical 1440x900 window; all four PNGs are 1800x1125 because of the same 125% display scaling.

Session library checks: [1440x900](docs/qt-library-1440.png) and [980x640](docs/qt-library-980.png). Both were captured from the Release build with `--library`; the rows are sessions saved through the GUI, not mock entries.

## Current scope

- Capture the display under the cursor, drag a region on any connected display, or pick a visible top-level window from the WINDOW menu.
- Arrow, rectangle, freehand, numbered pin, and opaque redaction marks.
- Wheel zoom anchored under the pointer between 10% and 800%; middle-drag or Space+left-drag pan; Ctrl+0 fits, Ctrl+1 returns to 100%, and Ctrl+= / Ctrl+- step the zoom.
- Undo and redo for marks and note edits.
- Save a session, reopen the most recent one, and export PNG + Markdown + JSON.
- Session library: LIBRARY or Ctrl+L lists saved sessions with capture time, image size, and mark count, and opens the selected row into the editor.
- Probe the foreground window with UI Automation, keep the tree in the session, and include it in the Markdown report.
- DNDL 3.0 (Precision Paper) interface driven by the Qt token export: paper and terminal themes, four font roles, zero radius, and 28/32/40/48 control heights.
- System tray menu with Show/Hide, Capture, Region, and Quit; closing the window hides it while the tray is available.
- Single-instance handoff: launching the executable again asks the running window to show and raise.

Not implemented yet: auto-update. The interface is English-only for now.

## Interface model

The window is not a themed panel. It is five object surfaces with separate jobs:

| Surface | Object | Properties | Relations | Actions | Space |
|---|---|---|---|---|---|
| Top bar | Command set | capture source, history availability, session state | Command group selects what the canvas receives; history operates on the document; session group owns persistence and library navigation | CAPTURE, REGION, WINDOW, UIA, undo, redo, SAVE, OPEN, LIBRARY, EXPORT | 56px high; 32px buttons; 12px group gaps |
| Tool rail | Mark tool | id, shortcut, checked state, icon | One checked tool at a time; the checked tool becomes the canvas pointer action | V, A, R, F, P, X or click; each button exposes an accessible name and shortcut tooltip | 56px wide; 40x48px buttons; 8px inset |
| Canvas | Capture and marks | image bounds, viewport, selection, empty state, zoom percent, fit/manual mode | Marks belong to the image; the view transform maps image coordinates to widget coordinates; chips report image size, zoom, FIT/MANUAL, and the current selection | Drag to draw; wheel zooms at the pointer; middle-drag or Space+left-drag pans; Ctrl+0/1/± set the view; Escape cancels; Delete/Backspace removes the selected mark; tool keys switch modes | 40px fit gutter; 1px image edge; no shadow |
| Inspector | Selected mark or document | source, dimensions, mark count, note, rectangle, UIA state | Four sections read the same selection: subject, note, automation, export | Edit the note; COPY MARKDOWN; EXPORT BUNDLE | 320px wide; 16px inset; 40px action buttons |
| Export dialog | Directory target | current directory, selected directory | Modal child of the main window; returns the destination for the bundle | Choose a directory or cancel | Non-native Qt dialog; system title bar; standard buttons |
| Session library | Saved session | directory, source, capture time, image size, mark count, integrity state | Rows are the direct child folders of the sessions root; the selected row drives the detail panel and its OPEN/DELETE actions | Arrow keys select; Enter opens; Delete asks for confirmation; REFRESH rescans; BACK returns to the canvas | List fills the remaining width; 320px detail; 44px rows; 16px inset |

The object chain is what drives the layout. Selecting a tool changes the canvas action, selecting a mark changes every inspector section, and saving or exporting consumes the document that the canvas edited. DNDL supplies the vocabulary and the material rules; it does not dictate a shared dashboard layout.

### Tokens

CMake includes `dist/qt/dndl3_tokens.h` from the sibling `dreamnight-design` checkout (DNDL 3.0, `kVersion` 3.0.0-rc.1) and fails at configure time when the header is missing. `ui/dndl_style.cpp` is the only translation unit that reads token values: it resolves every colour, size, font stack, and focus token by name through `dndl3::paper()` / `dndl3::terminal()`, then builds one QSS template per theme by placeholder replacement. The window, canvas, icons, and capture overlay call that layer instead of spelling colours or font sizes. No token number is copied into Qt source, and no CSS or font file is vendored. The default token directory is `../../dreamnight-design/dist/qt` relative to `qt`; override it with `-DBUGSHOT_DNDL_QT_DIR=<path>`.

The synthetic demo image in `loadDemoDocument()` still uses literal colors. Those pixels are captured content, not interface chrome, and they are deliberately outside the token layer; annotation colours in a session are document data for the same reason. The shell around them reads only DNDL 3.0 tokens.

## Zoom and pan

`CanvasWidget` keeps a view transform separate from `Document`: `Viewport` maps image pixels to widget coordinates through a scale and pan. Fit mode is recomputed from the canvas size; manual zoom is clamped to 10%-800%. `imageToWidget()` and `widgetToImage()` are the only conversion paths, so hit testing, drawing, and selection use the same transform as painting. Export renders the document pixels, not the viewport.

- Wheel: `qPow(1.1, angleDelta.y()/120)`; `panForAnchor()` keeps the image point under the pointer fixed.
- Pan: middle button or Space+left-drag; the cursor changes to open/closed hand. `clampPan()` keeps at least 96px of the image inside the canvas per axis, including at high zoom.
- Keyboard: Ctrl+0 fits, Ctrl+1 sets 100%, Ctrl+= and Ctrl++ zoom in by 1.25, Ctrl+- zooms out. Existing tool, undo, and delete shortcuts are unchanged.
- The canvas chips at the bottom-left and the footer both show the real percentage and `FIT` or `MANUAL`.
- `--view fit|<percent>` and `--pan X,Y` set a view for reproducible screenshots; `--view` accepts 10-800.

QtTest checks the anchor invariant to 1e-9, the four clamp edges, image/widget round trips, fit and 100%, the 10-800 limits, a mark drawn while the canvas is at 200% with a pan, and undo/redo through the main window. It also triggers Ctrl+0, Ctrl+1, Ctrl+=, and Ctrl+- against a shown main window. Real wheel, middle-drag, Space+left-drag, and touchpad input were not automated; see Known limits.

## Session library

LIBRARY in the session group and Ctrl+L switch the body to the session library. The page lists the direct child folders of `QStandardPaths::AppDataLocation/sessions` and shows the source name, capture time, image size, and mark count for each entry. An empty root gets an explicit empty state rather than a blank table. A folder with a missing, oversized, or invalid `session.json`, a bad schema version, an escaping image path, or an unreadable image header is listed as corrupt and cannot be opened or deleted. Selecting a valid row previews its `capture.png`; OPEN loads the manifest and image into the editor and clears the undo stack.

Delete removes exactly one selected session folder after a second confirmation. The store refuses the sessions root itself, paths outside the root, lexical traversal such as `newer/../older`, absolute paths that do not name a direct child, and symbolic links. The confirmation panel names the session and states that removal is permanent. CANCEL keeps the folder. The page supports arrow-key selection, Enter to open, Delete to begin confirmation, and Escape to cancel or return to the canvas. `--library` opens the page after startup for review screenshots.

The screenshots above were taken at 1440x900 and 980x640 from the Release build; both show three sessions created by SAVE in the GUI. The 1440x900 capture is 1800x1125 and the 980x640 capture is 1225x800 because of 125% display scaling.

## Build

Windows with MSYS2 UCRT64:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base}
export PATH="$MSYSTEM_PREFIX/bin:$PATH"
cmake -S qt -B qt/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$MSYSTEM_PREFIX" \
  -DBUGSHOT_DNDL_QT_DIR="$PWD/../dreamnight-design/dist/qt"
cmake --build qt/build --parallel
ctest --test-dir qt/build --output-on-failure
```

Run `qt/build/bugshot_qt.exe` to capture the desktop. `--demo` loads a synthetic capture, `--size 1440x900` sets the window size, `--screenshot <path>` writes the window to a PNG and exits, and `--no-tray` disables the tray and single-instance handshake so closing the window exits. `--view fit|<percent>` and `--pan X,Y` set the initial canvas view for screenshots; the percent form accepts 10-800. `--library` opens the saved-session library after startup.

The tree was built with Qt 6.11.1, GCC 16.1.0, CMake 4.3.4, and Ninja 1.12.1. Qt's `uic` is not used, so CMake keeps `AUTOUIC` off; `AUTOMOC` is also off because the sandbox that produced this migration blocks libuv-based subprocess output capture, so CMake runs `moc` itself and compiles the generated files. The DNDL header comes from `dreamnight-design` at configure time; it is not vendored into this repository.

## System tray

The GUI creates a `QSystemTrayIcon` with a `QMenu` containing Show/Hide, Capture, Region, and Quit. The icon is the generated capture glyph from `ui::applicationIcon()`; there is no separate `.ico` asset. Closing the window calls `closeEvent`, hides the window, clears any capture overlays, and ignores the event while the tray exists. Quit sets the quitting flag, closes the window for the normal shutdown path, and emits `quitRequested`, which `main.cpp` connects to `QApplication::quit`.

`main.cpp` names a per-user `QLocalServer` from a SHA-256 of `QStandardPaths::AppLocalDataLocation`. A later launch connects to that name, writes `show`, and exits 0; the running instance calls `showFromTray()`, which restores a minimized window, raises it, and asks Windows for the foreground. The handshake is skipped for `--screenshot` and `--no-tray`. If `QSystemTrayIcon::isSystemTrayAvailable()` is false, no tray is created and closing uses the ordinary path; if the local server cannot listen and no instance answers, startup continues with a warning.

A real run confirmed the close policy and the handoff: `WM_CLOSE` hid the window while the process stayed alive, and a second `--demo` launch exited 0 after the first window became visible again with the same `HWND`. The tray menu was then opened in a real run; UI Automation read Show, Capture, Region, and Quit, and invoking Quit ended the process. No tray screenshot is committed. QtTest covers the menu actions and the close/fallback policy; a real mouse click on the menu items, including Quit, was not automated.

## Portable package

With the MSYS2 prefix on `PATH`, run `qt/scripts/package-windows.ps1`. It installs the Release build into `qt/dist/Bugshot`, lets `windeployqt` add the Qt DLLs and plugins, then walks PE imports with `objdump -p` and copies the non-Qt runtime (MinGW, ICU, glib, harfbuzz, and their dependencies) next to the executable. The result is zipped as `qt/dist/Bugshot-0.1.0-win64-portable.zip`. If `windeployqt` cannot start (the agent sandbox blocks its `QProcess` pipes), pass `-RuntimeFrom <dir>` with a directory that already holds the same Qt release; only the runtime DLLs and plugin folders are copied from it, and the freshly installed executables stay authoritative.

The checked 3.0 package contained 46 files, 85,353,451 bytes extracted, and 34,456,843 bytes zipped. The packaged executable was byte-identical to `qt/build/bugshot_qt.exe` (SHA-256 `12FDB7979EF4F77CCABF41344A9777E2AFB3232EB791D2A7B73DB060B86DEEC9`). The portable folder omits the license texts; the installer stages a second copy with them.

### Windows installer

With the MSYS2 prefix on `PATH`, run `qt/installer/package-installer.ps1`. It invokes the portable packager, stages a copy as `qt/dist/Bugshot-installer`, adds `LICENSE.txt`, `THIRD-PARTY-NOTICES.txt`, and the license texts under `licenses/`, then compiles `qt/dist/Bugshot-0.1.0-win64-setup.exe` with NSIS. It accepts the same `-RuntimeFrom` and `-Makensis` options. The portable folder stays at 46 files; the staged installer payload had 118 files (85,912,346 bytes).

`makensis` must be on `PATH` or passed with `-Makensis`. On this machine the build used NSIS 3.04 from electron-builder's cache; the script falls back to that path and the standard NSIS install locations. The installer is per-user: it requests no elevation, installs to `%LOCALAPPDATA%\Programs\Bugshot`, creates a `Bugshot` Start Menu folder with the app and uninstaller, and registers the uninstaller under `HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\BugshotQt`. Silent install is `/S`; `uninstall.exe /S` removes the install directory, Start Menu folder, and registry key. Session data under `%APPDATA%\DreamNight\Bugshot` is not touched. The `.onInit` guard refuses install and uninstall while `bugshot_qt.exe` is running (silent exit 2); the default launcher can still return 0 because NSIS runs a temporary copy, so `uninstall.exe /S _?=$INSTDIR` is the form that propagates exit 2, at the cost of leaving `uninstall.exe` behind.

The 3.0 installer is 23,513,024 bytes, SHA-256 `AF6ED34F149459A36F24BF620E75D7CD54677272A5D35F19B6D3BB1C715F019F`. In the restricted agent sandbox, silent install into a custom `/D` directory exited 0 and installed the Release executable; a clean install of the earlier 0.1.0 package (SHA-256 `BDA0C2CECD90A9ED9936703C47B908DC1D0023B680D68592B79590A166DE3170`, executable `C73362D3BEF8D94DCB2819A0C0A5E5C290DFD4D34C14E867CDD7F97DD71DD540`) followed by this package over the same directory exited 0 for both and replaced the executable with `12FDB7979EF4F77CCABF41344A9777E2AFB3232EB791D2A7B73DB060B86DEEC9` (120 files installed). Silent uninstall exited 0 and removed the install directory. The installed build starts and renders the 3.0 shell at 1440x900 logical on a 125% display: `docs/installer/clean-install-3.0.png` (79,577 bytes, SHA-256 `AD248C6DD340222A45D712E1A9B5636583FD527C69806E5EE4A89C26A4AC8915`).

![Installed Bugshot Qt showing the fresh-session DNDL 3.0 shell at 1440x900 logical on a 125% display](docs/installer/clean-install-3.0.png)

The same sandbox denied HKCU writes, so the uninstaller registry values stayed at the old default path; it denied Start Menu file writes, so the two 2026-12-07 shortcuts were untouched; and `tasklist` returned `ERROR: Access denied` for every image name, so the running-app guard could not see the open app and both install and uninstall proceeded. Default `%LOCALAPPDATA%` installation, registry and Start Menu cleanup, running-app exit 2, upgrade on a normal desktop, and system-wide installation therefore remain unverified for this build. `windeployqt` was also blocked by the sandbox, so the runtime payload came from the existing same-version deployment (the checked Qt DLLs were byte-identical to the MSYS2 prefix). The installer is not code-signed (`Get-AuthenticodeSignature` reports `NotSigned`), so Windows SmartScreen may warn.

## Capture path

`captureDesktop()` enumerates monitors with `EnumDisplayMonitors`, then copies the virtual desktop into a 32-bit DIB with `BitBlt(..., SRCCOPY | CAPTUREBLT)`. `sliceForMonitor()` cuts each monitor's physical rectangle out of that image.

Region capture opens one frameless overlay per monitor. The drag rectangle is converted from logical coordinates to physical pixels on that monitor, cropped from the captured slice, and passed back with the physical rectangle. The overlay does not scale the screenshot, so a 125% display still selects the pixels the user saw.

Window capture fills the WINDOW menu with `EnumWindows` results: visible, non-minimized, non-cloaked top-level windows that have a title and a non-empty rectangle. The selected `HWND` is captured on a worker thread, so a blocking `PrintWindow` does not stall the interface. `captureWindow()` prefers `DwmGetWindowAttribute(DWMWA_EXTENDED_FRAME_BOUNDS)`, calls `PrintWindow(PW_RENDERFULLCONTENT)`, retries without the flag when the surface is blank, and falls back to `BitBlt` from the window DC. The window title becomes the session source; a failed capture keeps the current document.

## UI Automation

`UIA` waits three seconds so the target window can be focused, then walks the foreground window's Control View tree (`ControlViewWalker`) through `CUIAutomation`. The tree is capped at depth 4 and 200 nodes; the inspector reports the node count, elapsed time, and whether the walk was truncated. The snapshot is written to `session.json` under `automation` and appended to the Markdown report. It is a point-in-time snapshot, not a live subscription. COM is initialized per probe with `CoInitializeEx(COINIT_APARTMENTTHREADED)`; an existing apartment with a different threading model is accepted without reinitializing.

## MCP server (stdio)

`bugshot_mcp` is a separate console target that exposes saved sessions over JSON-RPC 2.0 on stdin/stdout. The GUI does not start it, and it does not open a port. `list_sessions` returns metadata and marks sessions whose manifest fails validation as unreadable. `read_session` validates the manifest and image path, then reports the image byte size, file SHA-256, declared and computed pixel SHA-256, and whether they match. `read_annotations` returns the annotation array. Unknown tools, absolute and parent-relative image paths, symlinks, and junctions are rejected. stdout carries one JSON object per line; stderr carries only the startup line. Input is limited to 1 MiB per message and handled sequentially.

Run `qt/build/bugshot_mcp.exe --sessions-dir <directory>`. Without the flag it uses the same sessions directory as the GUI. The server is read-only: it has no capture, write, delete, or export tool.

Session bundles go under `%APPDATA%\DreamNight\Bugshot\sessions\<timestamp>\`, with `session.json` and `capture.png`. Saves use `QSaveFile`. Loading validates that `imageFile` stays inside the session directory and that the PNG hash matches the manifest, so an edited manifest cannot point at an arbitrary file.

Redactions are opaque quads drawn into the exported PNG. They are not reversible from the export; the editable session keeps the original pixels and the redaction geometry.

## Layout

| Path | Contents |
|------|----------|
| `src/core` | Document, annotations, undo commands, annotation renderer |
| `src/platform/win` | Monitor enumeration, GDI desktop capture, slicing, window capture, UI Automation probe |
| `src/ui` | Main window, canvas, session library, per-monitor region overlay, UI Automation and window-capture runners |
| `src/infra` | Session enumeration and deletion, session and bundle serialization, Markdown |
| `src/mcp` | Read-only MCP stdio server and session reader |
| `tests` | Qt Test suite, run with the offscreen platform plugin |

## Tests

`ctest` runs one wrapper over four Qt Test executables with the offscreen platform plugin, 49 test functions in total. It covers coordinate mapping, viewport round trips, hit testing, undo/redo, opaque redaction, session round trip, UI Automation snapshot serialization and a real probe, manifest tamper rejection, path escape rejection, bundle artifacts, real desktop capture, physical-pixel region cropping, saving a demo session from the main window, enumeration plus capture of top-level windows, the asynchronous window-capture runner, DNDL 3.0 token values, both themes, four font roles, zero radius, 28/32/40/48 control heights, focus-ring contrast, and the application QSS, the registered shortcuts plus accessible names of the six mark tools, the anchored zoom/pan transform and its clamp edges, a mark drawn at 200% with undo/redo, Ctrl+0/1/± activation, the tray menu, close-to-tray, restore, fallback, and `--no-tray` construction policies, session sorting with corrupt entries, library confirmation and cancellation of deletion, traversal and symlink rejection, and opening a selected session into the editor. The Windows-only `CaptureResourceTests` runs 6 warmup captures and then 80 measured iterations for the virtual desktop plus a centered region, and another 80 for a native test window; every iteration checks that the image is non-null and matches the requested physical size, then compares `GetGuiResources(GR_GDIOBJECTS)` and `GR_USEROBJECTS` against the baseline, failing on growth above 8 objects. On this machine both categories stayed at 3 GDI / 20-22 USER objects, and the test skips a category when that capture path is unavailable. This handle check is a bounded regression guard, not a proof that no resource can leak: it covers the tested paths on one desktop session and does not count GPU or other memory. The desktop test skips when no display is available; it passed on the development machine. Passing `-platform offscreen` keeps the GUI tests headless; the overlay test logs a harmless `raise()` warning because that platform plugin has no window manager. The MCP tests launch the server as a subprocess and cover initialize, tools/list, session listing and reading, annotations, unknown tools, corrupt and tampered sessions, path escapes, a junction fallback when symlink creation is unavailable, and the application name shared with the GUI. On the machine that produced this migration the Debug run reported 33 BugshotTests results (all passed), 5 window-capture, 4 capture-resource, and 2 MCP passes, with 5 MCP cases blocked by the sandbox's `QProcess` named-pipe denial and 1 skipped (symlink creation); `ctest` therefore exited 8 on that host. The MCP server itself was verified directly over stdio (valid JSON-RPC `initialize` response, exit 0). A normal desktop shell without those restrictions is expected to pass all MCP cases, but that has not been re-run here.

## Known limits

- Multi-monitor capture is implemented per monitor, but a mixed-DPI multi-monitor desk has not been tested on hardware.
- GDI capture can return black frames for protected or hardware-accelerated content.
- The overlay is a normal top-level window; it may not cover exclusive fullscreen applications.
- `PrintWindow` is synchronous and cannot be cancelled. A target that stops responding may keep its capture worker alive after the window closes, and the late result is discarded.
- The WINDOW menu only lists visible, titled top-level windows; cloaked, minimized, and untitled windows are omitted.
- The Windows installer is unsigned and per-user. Install, upgrade-over, and uninstall into a custom `/D` directory were verified on one Windows 11 machine, but under a sandbox that denied HKCU and Start Menu writes and made `tasklist` fail, so the registry and shortcut cleanup and the running-app guard are unverified for this build. Default `%LOCALAPPDATA%` installation, system-wide install, and other Windows versions are also unverified.
- The UI Automation probe only reads the current foreground window, caps the tree at depth 4 and 200 nodes, and does not follow live changes.
- The MCP server is read-only and stdio-only; it does not authenticate clients and is not a replacement for the Electron HTTP/SSE server.
- The interface was checked at 1440x900 and 980x640 in both paper and terminal themes on one 125% display, plus 1280x820 in paper. Other scale factors, 200% OS scaling, mixed-DPI desks, and a real screen-reader pass are unverified; the desktop window has a 980x640 minimum and no 320px layout target.
- DNDL motion tokens are not used because the Qt shell has no animated transitions; adding animation would not be justified by the current interaction model. The selected theme is not persisted across runs: each launch starts in paper unless `--theme terminal` is passed or THEME is toggled.
- Wheel, middle-drag, Space+left-drag, and touchpad gestures were not exercised as real input. The view screenshots use `--view`/`--pan`, and the keyboard assertions run against a shown window on the offscreen platform.
- Tray screenshots are not committed; real mouse clicks on the tray menu, including Quit, were not automated (the UI Automation invocation path was exercised). Explorer restart with a live tray icon and other desktop shells were not tested. The single-instance socket is per-user and has no authentication.
- The session library has one root, `QStandardPaths::AppDataLocation/sessions`; it is not configurable in the GUI. Corrupt detection reads the manifest and image header/dimensions, not the full PNG payload or every annotation. Deletion is permanent, limited to a direct child of that root, and does not lock against another process editing the same folder. QtTest exercises the confirmation panel; a real mouse click through that panel was not automated.
- The MCP QtTest cases cannot start `bugshot_mcp.exe` under the agent sandbox that produced this migration (`QProcess` named-pipe access denied); 2 pass, 5 are environment-blocked, and 1 skips symlink creation. The server itself was verified over stdio. `ctest` therefore exits 8 on that host.
- There is no crash reporting or telemetry.

## Font

No font files are bundled. The QSS uses the DNDL 3.0 four-role stacks (`--d3-font-display`, `--d3-font-sans`, `--d3-font-narrow`, `--d3-font-mono`), and `QFontDatabase` picks the first installed family at runtime: Noto/Source Han/SimSun for display, Noto/Segoe UI/YaHei for sans, Oswald/Arial Narrow/Roboto Condensed for numerals, and IBM Plex Mono/Consolas/Courier New for technical text. If none of a stack's families is installed, Qt falls back to the platform default for that role.