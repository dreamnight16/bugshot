# Bugshot Qt

C++20 / Qt 6 implementation of Bugshot. This tree is a working vertical slice, developed alongside the Electron app at the repository root. The Electron edition remains the stable release; this one is where native capture and editing continue.

## Current scope

- Capture the display under the cursor, or drag a region on any connected display.
- Arrow, rectangle, freehand, numbered pin, and opaque redaction marks.
- Undo and redo for marks and note edits.
- Save a session, reopen the most recent one, and export PNG + Markdown + JSON.
- DreamNight Design Language interface with the bundled Dela Gothic One display face.

Not implemented yet: window capture, UI Automation lookup, MCP server, tray icon, auto-update, zoom/pan, and an installer. The interface is English-only for now.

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

## Capture path

`captureDesktop()` enumerates monitors with `EnumDisplayMonitors`, then copies the virtual desktop into a 32-bit DIB with `BitBlt(..., SRCCOPY | CAPTUREBLT)`. `sliceForMonitor()` cuts each monitor's physical rectangle out of that image.

Region capture opens one frameless overlay per monitor. The drag rectangle is converted from logical coordinates to physical pixels on that monitor, cropped from the captured slice, and passed back with the physical rectangle. The overlay does not scale the screenshot, so a 125% display still selects the pixels the user saw.

Session bundles go under `%APPDATA%\DreamNight\Bugshot\sessions\<timestamp>\`, with `session.json` and `capture.png`. Saves use `QSaveFile`. Loading validates that `imageFile` stays inside the session directory and that the PNG hash matches the manifest, so an edited manifest cannot point at an arbitrary file.

Redactions are opaque quads drawn into the exported PNG. They are not reversible from the export; the editable session keeps the original pixels and the redaction geometry.

## Layout

| Path | Contents |
|------|----------|
| `src/core` | Document, annotations, undo commands, annotation renderer |
| `src/platform/win` | Monitor enumeration, GDI desktop capture, slicing |
| `src/ui` | Main window, canvas, per-monitor region overlay |
| `src/infra` | Session and bundle serialization, Markdown |
| `tests` | Qt Test suite, run with the offscreen platform plugin |

## Tests

The Qt Test executable contains 14 cases; `ctest` runs it once with the offscreen platform plugin: coordinate mapping, viewport round trips, hit testing, undo/redo, opaque redaction, session round trip, manifest tamper rejection, path escape rejection, bundle artifacts, real desktop capture, physical-pixel region cropping, and saving a demo session from the main window. The desktop test skips when no display is available; it passed on the development machine. Passing `-platform offscreen` keeps the GUI tests headless; the overlay test logs a harmless `raise()` warning because that platform plugin has no window manager.

## Known limits

- Multi-monitor capture is implemented per monitor, but a mixed-DPI multi-monitor desk has not been tested on hardware.
- GDI capture can return black frames for protected or hardware-accelerated content.
- The overlay is a normal top-level window; it may not cover exclusive fullscreen applications.
- There is no crash reporting or telemetry.

## Font

`resources/fonts/DelaGothicOne.ttf` is Dela Gothic One by The Dela Gothic Project Authors, licensed under the SIL Open Font License 1.1. The license text is in `resources/fonts/OFL.txt`.