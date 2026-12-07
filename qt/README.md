# Bugshot Qt

C++20 / Qt 6 implementation of Bugshot. This tree is a working vertical slice, developed alongside the Electron app at the repository root. The Electron edition remains the stable release; this one is where native capture and editing continue.

## Current scope

- Capture the display under the cursor, drag a region on any connected display, or pick a visible top-level window from the WINDOW menu.
- Arrow, rectangle, freehand, numbered pin, and opaque redaction marks.
- Undo and redo for marks and note edits.
- Save a session, reopen the most recent one, and export PNG + Markdown + JSON.
- Probe the foreground window with UI Automation, keep the tree in the session, and include it in the Markdown report.
- DreamNight Design Language interface with the bundled Dela Gothic One display face.

Not implemented yet: tray icon, auto-update, zoom/pan, and an installer. The interface is English-only for now.

## Build

Windows with MSYS2 UCRT64:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base}
export PATH="$MSYSTEM_PREFIX/bin:$PATH"
cmake -S qt -B qt/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$MSYSTEM_PREFIX"
cmake --build qt/build --parallel
ctest --test-dir qt/build --output-on-failure
```

Run `qt/build/bugshot_qt.exe` to capture the desktop. `--demo` loads a synthetic capture, and `--screenshot <path>` writes the window to a PNG and exits.

The tree was built with Qt 6.11.1, GCC 16.1.0, CMake 4.3.4, and Ninja 1.12.1. Qt's `uic` is not used, so CMake keeps `AUTOUIC` off.

## Portable package

With the MSYS2 prefix on `PATH`, run `qt/scripts/package-windows.ps1`. It installs the Release build into `qt/dist/Bugshot`, lets `windeployqt` add the Qt DLLs and plugins, then walks PE imports with `objdump -p` and copies the non-Qt runtime (MinGW, ICU, glib, harfbuzz, and their dependencies) next to the executable. The result is zipped as `qt/dist/Bugshot-0.1.0-win64-portable.zip`.

The checked package contained 43 files and was 35,786,408 bytes zipped. Extracted to a clean directory and launched with `PATH` set to `C:\Windows\system32;C:\Windows`, `bugshot_qt.exe --demo --screenshot portable.png` exited 0 and wrote a 1650x1075 PNG.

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
| `src/ui` | Main window, canvas, per-monitor region overlay, UI Automation and window-capture runners |
| `src/infra` | Session and bundle serialization, Markdown |
| `src/mcp` | Read-only MCP stdio server and session reader |
| `tests` | Qt Test suite, run with the offscreen platform plugin |

## Tests

`ctest` runs one Qt Test executable with the offscreen platform plugin. It covers coordinate mapping, viewport round trips, hit testing, undo/redo, opaque redaction, session round trip, UI Automation snapshot serialization and a real probe, manifest tamper rejection, path escape rejection, bundle artifacts, real desktop capture, physical-pixel region cropping, saving a demo session from the main window, enumeration plus capture of top-level windows, and the asynchronous window-capture runner. The desktop test skips when no display is available; it passed on the development machine. Passing `-platform offscreen` keeps the GUI tests headless; the overlay test logs a harmless `raise()` warning because that platform plugin has no window manager. The MCP tests launch the server as a subprocess and cover initialize, tools/list, session listing and reading, annotations, unknown tools, corrupt and tampered sessions, path escapes, a junction fallback when symlink creation is unavailable, and the application name shared with the GUI. On Windows the executable reports 32 passed, 0 failed, 0 skipped.

## Known limits

- Multi-monitor capture is implemented per monitor, but a mixed-DPI multi-monitor desk has not been tested on hardware.
- GDI capture can return black frames for protected or hardware-accelerated content.
- The overlay is a normal top-level window; it may not cover exclusive fullscreen applications.
- `PrintWindow` is synchronous and cannot be cancelled. A target that stops responding may keep its capture worker alive after the window closes, and the late result is discarded.
- The WINDOW menu only lists visible, titled top-level windows; cloaked, minimized, and untitled windows are omitted.
- The UI Automation probe only reads the current foreground window, caps the tree at depth 4 and 200 nodes, and does not follow live changes.
- The MCP server is read-only and stdio-only; it does not authenticate clients and is not a replacement for the Electron HTTP/SSE server.
- There is no crash reporting or telemetry.

## Font

`resources/fonts/DelaGothicOne.ttf` is Dela Gothic One by The Dela Gothic Project Authors, licensed under the SIL Open Font License 1.1. The license text is in `resources/fonts/OFL.txt`.