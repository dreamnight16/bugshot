# DNDL 3.0 migration decisions

This file records every place where the Qt tree departs from, or cannot fully
express, the DNDL 3.0 fixed layer. Clause IDs refer to
`dreamnight-design/SPEC.html`. The migration kept the capture, annotation,
session, MCP, tray, and single-instance behaviour; only the visual shell and the
Qt widget styling changed, plus the test seams and DNDL test assertions listed
below.

Baseline: `dreamnight-design` main `2af9962` (3.0.0-rc.1, tag
`dndl-3.0.0-rc.1`), contract `audit/dndl3-migration/MIGRATION-CONTRACT.md`.

## Fixed layer

Qt does not consume `tokens.css`, `dndl.css`, or `js/dndl.js`. The fixed layer
for this target is the Qt export generated from `tokens.css`:
`dreamnight-design/dist/qt/dndl3_tokens.h` (namespace `dndl3`, `kVersion`
`3.0.0-rc.1`, 133 tokens, 6 density overrides). CMake includes it from the
sibling checkout at configure time and fails when it is missing; it is not
vendored here. No token value is copied into Qt source: `ui/dndl_style.cpp`
resolves every colour, size, font stack, and duration by name through
`dndl3::paper()` / `dndl3::terminal()`.

The 2.0 product token override (`shot`: cream, blue primary, acid focus) and
the bundled Dela Gothic One face were removed. `resources/`,
`resources/fonts/DelaGothicOne.ttf`, `resources/fonts/OFL.txt`, and the qrc
registration are gone; the installer notice no longer lists that font.

## Theme

`--theme paper|terminal` selects the theme at launch and `THEME` in the top bar
toggles it. Both themes render from one QSS template through placeholder
replacement, so a size or font change cannot drift between them. The theme is
not persisted across runs; the previous session behaviour is unchanged.

## Font roles (TYPE-01, TYPE-02)

| Role | Token | Used for |
|---|---|---|
| Serif display | `--d3-font-display` | wordmark, page titles, empty-state headline |
| Sans | `--d3-font-sans` | body copy, buttons, inputs, labels, notes |
| Narrow | `--d3-font-narrow` | section indices, inspector numbers, zoom percent, library counts |
| Mono | `--d3-font-mono` | paths, hashes, shortcut chip, technical hints |

Font stacks are resolved at runtime with `QFontDatabase`; the first installed
family wins, so a machine without Noto falls back to SimSun/Segoe UI/Arial
Narrow/Consolas rather than to a generic default. No font files are bundled.

## Geometry

| Surface | Value | Source |
|---|---|---|
| Top bar | 56px | `--d3-layout-topbar` |
| Tool rail | 56px wide | `--d3-layout-rail` |
| Rail buttons | 40x48 | rail minus 2x8 inset, `--d3-control-lg` |
| Header buttons | 32px | `--d3-control-sm` |
| Export / primary actions | 40px | `--d3-control-md` |
| Footer | 32px | `--d3-control-sm` |
| Inspector / library detail | 320px | own layout class |
| Radius | 0 everywhere | `--d3-radius` |
| Borders | 1px default, 2px focus | `--d3-border`, `--d3-border-strong` |

## Offsets and unrepresentable rules

1. **CTRL-02 / A11Y-02 - focus ring.** Qt style sheets ignore the CSS `outline`
   property, so the fixed layer's 2px outline is implemented as a 2px
   `border` (or `border-color`) painted on `:focus` for every button variant,
   tool button, and the note field, using `--d3-focus`. The border replaces the
   1px resting border rather than adding geometry outside the widget, which
   keeps the ring inside the painted rectangle. Every control is reachable with
   Tab; `Esc` closes menus, popups, the region overlay, and the session library
   and returns focus to the triggering button. Evidence: `QPushButton:focus`,
   `QToolButton#RailTool:focus`, `QToolButton:focus`, `QLineEdit:focus`, and
   the per-variant focus selectors in `ui/dndl_style.cpp`; the focus contrast
   test asserts >= 3:1 in both themes.
2. **GEO-01 - native popups.** QMenu, QToolTip, and QMessageBox are drawn by
   Qt/Windows, not by page CSS. Their QSS rules set the same token colours,
   border, and 0 radius; a native window frame still comes from the OS. The
   non-native export dialog uses Qt's own chrome and is styled by the same
   sheet.
3. **MOT-01 - motion.** The shell has no animated transitions, so the motion
   tokens are unresolved. No infinite or decorative animation exists.
4. **CONT-01 - demo content.** The synthetic demo image in
   `loadDemoDocument()` paints its own pixels with literal colors; those pixels
   are captured content, not interface chrome. Annotation colours are document
   data for the same reason (redaction stays opaque black). The demo source
   label is "Demo · Orbit support console".
5. **A11Y-06 - 200% scaling / 320px.** This is a desktop Qt window with a
   980x640 minimum; there is no 320px layout target. Screenshots were taken at
   125% display scaling. 200% OS scaling and a real screen-reader pass are
   unverified.
6. **Density.** Only the base scale is applied. The `compact` and
   `comfortable` density overrides are not used: `comfortable` sets
   `control-md` 44 and `control-lg` 52, which violates CTRL-01 (28/32/40/48).
7. **Canvas fit value.** The fit-to-window zoom for 1440x900 is 76.875%
   (`(1440 - 56 rail - 320 inspector - 2 x 40 gutter) / 1280`), not the 75% the
   2.0 geometry produced. The test assertion was updated to the geometry-derived
   value; the 200% marked-canvas test was left untouched. Both pass.

## Test seams (MIG-03)

The sandbox that produced this migration denies writes to
`QTemporaryDir` locations under the AppData profile (ACL), and
`QTemporaryDir` inherits that restriction. Two seams were added, both scoped to
tests only:

- `tests/scratch_dir.h` creates the scratch directory directly under
  `QDir::tempPath()` (inherited ACLs) instead of `QTemporaryDir`. It is used by
  the nine tests and the MCP tests that need a writable root.
- `infra::session_store.cpp` honours `BUGSHOT_TEST_SESSIONS_ROOT` only when
  `QStandardPaths::isTestModeEnabled()` is true (the test executable sets it).
  Outside the test mode the path is unchanged.

Test names, expected values, and coverage are unchanged apart from the
already-approved 3.0 design assertions and the fit value above. The suite still
reports 33 BugshotTests results (31 functions plus init/cleanup), 5 window
capture, 4 capture resources, and 8 MCP cases.

## MCP test boundary

`McpStdioTests` starts `bugshot_mcp.exe` with `QProcess`. This agent sandbox
denies the named-pipe / process mechanism (`QProcess: CreateFile failed`,
access denied), which a minimal Qt-only probe reproduced without product code.
The server itself works: feeding it an `initialize` line over stdio returns a
valid JSON-RPC response and exits 0. Under the restricted sandbox that produced
2 passed, 5 environment-blocked and 1 skipped, so `ctest` reported 1/1 failed
with exit 8. Re-run under the current full-access policy, all four suites pass:
50 QtTest entries, 0 failed, 0 skipped, and `ctest` reports 1/1 passed with
exit 0. The earlier failure was a host limitation, not a product failure.

## Frozen surfaces

- The Electron tree at the repository root is out of scope and unchanged; its
  `index.html` and `src/styles` still consume the 2.0 vendor copy by design.
- `qt/installer` was rebuilt in the `adc68b3` follow-up. The README's installer
  sizes and hashes refer to that build, and its install, upgrade and uninstall
  evidence is recorded there.
