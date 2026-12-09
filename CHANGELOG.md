# Changelog

## [1.2.1] - 2026-12-09 (installer)

### Fixed

- Upgrading replaces the previous installation tree, so files removed from the package no longer survive. A fresh install leaves unrelated files in a non-empty target directory untouched.

## [1.2.0] - 2026-12-09

### Added

- Qt 6 / C++20 desktop application is the packaged Windows release.
- Display, region, and window capture; pin, arrow, rectangle, freehand, and opaque redaction marks; undo and redo.
- UI Automation snapshot of the foreground window, stored in the session and Markdown report.
- Session save/open and a library with capture time, image size, mark count, and corrupt-entry detection.
- PNG, Markdown, and JSON export.
- DNDL 3.0 paper and terminal themes.
- System tray, close-to-tray, and single-instance handoff.
- Read-only MCP server over stdio.
- Per-user NSIS installer and portable ZIP.

### Known limits

- The installer is unsigned.
- The interface is English-only.
- Auto-update is not implemented.
