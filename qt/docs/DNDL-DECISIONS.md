# DNDL 4.0 migration decisions

## Fixed layer

- Source of truth: `dreamnight-design` branch `dndl-4.0`, commit `44ae52b45343494d5b753aaa8998d95a7e852852`. The design layer is not edited or copied into this repository.
- Qt consumption: CMake `BUGSHOT_DNDL_QT_DIR` (default sibling `../../dreamnight-design/dist/qt`) must contain `dndl4_tokens.h`; configure fails otherwise.
- Header contract: namespace `dndl4`, `kVersion` `4.0.0-alpha.1`, 215 tokens with paper and ink values. `ui/dndl_style.cpp` is the only translation unit that reads token values, through `dndl4::paper()`, `dndl4::ink()`, and `dndl4::value()`.
- Legacy DNDL 3.0 names (`dndl3_tokens.h`, `dndl3::`, `--d3-*`) are removed from source, tests, and build files. The migration does not claim pixel parity with the archived 3.0 specification.

## Theme and surfaces

- `Theme::Paper` (default, light) and `Theme::Terminal` (dark ink) select the paper or ink column of the same token header. The `THEME` top-bar button toggles between them; `--theme paper|terminal` sets the initial value. Theme selection is not persisted.
- The top bar is always the DNDL 4.0 dark command header (`--dndl-header-bg`, `--dndl-header-ink`, `--dndl-header-muted`, `--dndl-header-surface`, `--dndl-header-line`) in both themes, with the primary capture action as a yellow fill (`--dndl-header-yellow`, `--dndl-on-yellow`). This gives the window the console composition: dark command bar, light or ink work area, dense inspector.
- Paper: canvas `--dndl-canvas`, panels `--dndl-surface`, sunken footer `--dndl-surface-sunken`, ink text `--dndl-ink`. Terminal: canvas `--dndl-canvas` (ink), panels `--dndl-surface`, raised controls `--dndl-surface-raised`, sunken footer `--dndl-canvas`-adjacent `--dndl-surface-sunken`.
- Primary action: `--dndl-primary` with `--dndl-on-primary` (paper `#0075a9` white text, 5.10:1; terminal `#18d1ff` black text). Accent bars and markers use `--dndl-accent`; links and active rail text use `--dndl-link`. Yellow is a fill or status marker only. Red (`--dndl-danger`, `--dndl-danger-fill`) is limited to the REDACT tool mark and destructive/error states.
- Focus is a 2px border in `--dndl-focus` on `:focus` for every focusable control class. Radius stays 0; borders are 1px `--dndl-line` or `--dndl-line-strong`. There are no gradients, shadows, blur, glow, corner cuts, or diagonal bands.

## Fonts

- Three roles from the token stacks: display (`--dndl-font-display`: Saira, Noto Sans SC), sans (`--dndl-font-sans`: Noto Sans SC, PingFang SC, HarmonyOS Sans SC, Microsoft YaHei), mono (`--dndl-font-mono`: IBM Plex Mono, Cascadia Mono, Consolas, Liberation Mono). `narrowFont` is kept as an alias of the display role; DNDL 4.0 has no separate narrow role.
- Bundled in `qt/assets/fonts/` and compiled via `qt/assets/fonts.qrc`: `Saira-Regular/SemiBold/Bold/ExtraBold.ttf` (static instances of fixed-layer `saira-var.ttf` at wght 400/600/700/800 and wdth 100; the variable font's default instance is Thin, so the bundled builds are instanced) and `IBMPlexMono-Regular.ttf` (converted from fixed-layer `plex-mono.woff2`, same glyph set). Both carry their SIL OFL 1.1 texts beside them.
- Noto Sans SC is resolved from installed system families; the fixed layer ships it only as WOFF2, which Qt cannot register as a font file. When absent the stack falls back to Microsoft YaHei and then the platform default.
- `QFontDatabase::addApplicationFont` runs once; resolution walks each stack against installed families and caches the pick.

## Layout and geometry

| Part | DNDL 4.0 source | Value |
|---|---|---|
| Top bar | `--dndl-topbar`, header tokens | 56px high, buttons 30px (`--dndl-control-sm`) |
| Tool rail | `--dndl-rail` | 200px wide, 176x36px buttons (`--dndl-control-md`), 4px active accent bar |
| Canvas inset | `--dndl-space-6` | 24px each side |
| Inspector | own class (not a token) | 320px wide, 16px padding, export 36px, secondary 30px |
| Footer | `--dndl-control-md` | 36px high |
| Status markers | `--dndl-accent`, `--dndl-danger` | 6px square dot plus text; state never color alone |

- Controls consume 24/30/36/44/48 (`--dndl-control-xs` through `--dndl-control-xl`); the smallest Chinese/label text uses `--dndl-fs-11` and `--dndl-fs-12`, body and metadata `--dndl-fs-13` through `--dndl-fs-15`. Spacing uses 4px-multiple tokens (`--dndl-space-1` through `--dndl-space-8`).
- Fit-to-window inset is 24px per side. At 1440x900 this gives `(1440 - 200 - 320 - 48) / 1280 = 68.125%`. The height is not the binding constraint at that size.
- The old 56px rail, 40px control height, and 40px canvas gutter are retired. Minimum window size stays 980x640; there is one density mode.
- Canvas background is a 1px square grid every 32px on `--dndl-line-soft` over `--dndl-surface-sunken`, replacing the DNDL 3.0 dot grid. The captured image draws without a drop shadow and gets a 1px `--dndl-line-strong` frame. HUD chips use the dark header surface with `--dndl-mono` 11px text and 24px height.
- Region-capture overlay: outside mask uses `--dndl-overlay`; selection border is 2px `--dndl-focus` with 8px corner ticks; hint and dimension badges use `--dndl-header-bg` fill, 1px `--dndl-header-line`, and `--dndl-header-ink` mono text.
- Icons: 24-unit grid, 1.75px strokes, square caps and miter joins, matching the fixed-layer icon sprite grammar. The application icon reproduces the fixed-layer `mark.svg` geometry (dark tile, blue bar, light bar, outlined square).
- Session library adopts the same shell and footer; its list/detail split stays 320px, with the same button heights and focus ring. Existing object names (`EditorPage`, `SessionLibraryPage`, `LibraryStack`, `SessionTree`, `ConfirmPanel`, `Danger`, `CancelDeleteButton`, `ConfirmDeleteButton`) are preserved for tests and automation.
- Copy is short and factual: section numbers 01-04 and the `DNDL 3.0` rail label were removed; section headings are SUBJECT, NOTE, AUTOMATION, EXPORT. Status text uses plain sentences and a tone-aware square marker. Real names, source titles, dimensions, and shortcuts are unchanged.

## Offsets and constraints

- Native popups (`QMenu`, `QToolTip`, `QMessageBox`, non-native `QFileDialog`) are styled through the QSS template rather than custom widgets. `QMenu` closes on Esc through Qt's native behavior; no custom popup was added.
- No motion tokens are consumed: the interface has no animations, so `prefers-reduced-motion` has nothing to suppress. Hover and press feedback are state colors with no translation or fade.
- The demo capture is a synthetic image painted with literal pixels; it is labeled "Demo" in the inspector and is not interface chrome. Token resolution is not applied to captured content.
- The demo document and annotation colors are unchanged, so existing geometry and pixel tests stay valid.
- Fixed-layer limitation reported, not patched: in paper theme `--dndl-focus` (`#0098dc`) on `--dndl-canvas` (`#f5f5f5`) measures 2.95:1, below 3.0:1. The UI places no focusable control directly on the canvas and tests cover focus on surface, surface-raised, header background, primary fill, and danger. If a focusable canvas overlay is added later, draw its ring with a `--dndl-line-strong` outer edge or place it on a surface token.
- Paper header tokens: `--dndl-header-ink` on `--dndl-header-bg` and `--dndl-on-yellow` on `--dndl-header-yellow` pass 4.5:1 and are asserted in tests.
- `QLineEdit` note text clips at the right padding under native Qt line-edit scrolling; text scrolls horizontally while editing. No behavior was changed.

## Tests and evidence

- `qt/tests/test_bugshot.cpp` was updated, not weakened: token assertions now read the DNDL 4.0 values (`#f5f5f5`, `#ffffff`, `#1d1f20`, `#0098dc`, `#0075a9`, radius 0, controls 24/30/36/44/48, rail 200, top bar 56), font roles assert `Saira` and `IBM Plex Mono` load from the bundle, contrast and focus selector lists cover the DNDL 4.0 tokens and button variants, and fit-view expectations follow the new geometry (68.125% at 1440x900, 226% on the 500x300 canvas test).
- Suite run on the final build: 50 QtTest entries, 0 failed, 0 skipped; `ctest` 100% passed.
- Screenshots under `qt/docs/screenshots/dndl4/` are real window grabs from the Release build at 125% display scaling (logical 1440x900 yields 1800x1125 PNG; compact logical 1024x720 yields 1280x900). Files: `editor-paper-1440.png`, `editor-terminal-1440.png`, `library-paper-1440.png`, `editor-paper-compact.png`, plus `before-paper-1440.png`, `before-terminal-1440.png`, `before-paper-compact.png` captured from the pre-migration master build. No offscreen rendering is used for these images; tests use the offscreen plugin.
- Not exercised as real input in this migration: mouse drag on canvas, wheel zoom, region overlay capture, tray menu clicks, real multi-monitor DPI layouts. Existing tests cover the transform, overlay geometry, and capture paths; keyboard shortcuts and button actions are tested through Qt event dispatch.
- Frozen scope: the old runtime fallback release at tag `v1.1.0` was not modified or moved. The archived DNDL 3.0-era images were replaced by the DNDL 4.0 set; the installer screenshot under `qt/docs/installer/` documents the previously shipped 1.2.0 installer binary and is kept as installer evidence, not as current UI.
