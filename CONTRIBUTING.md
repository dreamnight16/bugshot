# Contributing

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

The DNDL 4.0 token header (215 tokens) comes from a sibling dreamnight-design checkout. Set `-DBUGSHOT_DNDL_QT_DIR` when it lives elsewhere.

## Code

- C++20, Qt 6.11, RAII, value semantics, const correctness.
- No raw `new`/`delete`; ownership stays explicit.
- UI colours, sizes, and fonts come from `ui/dndl_style.cpp` token resolution. Do not copy token values into widgets; bundled Saira and IBM Plex Mono files live under `qt/assets/fonts/` with their OFL licenses.
- Capture, annotation, and session data stay separate from the view transform.
- Tests use Qt Test and run with the offscreen platform plugin.

## Before submitting

```bash
cmake --build qt/build --parallel
ctest --test-dir qt/build --output-on-failure
git diff --check
```

Add a test for a new capture path, annotation command, session validation rule, or protocol tool. Update `qt/README.md` and `CHANGELOG.md` when behaviour or packaging changes.

## Commits

Use Conventional Commits:

```
feat: add window capture mode
fix: correct region crop at 125% scaling
docs: record installer verification
```

## Pull requests

- Build and test locally.
- Describe the Windows version, Qt version, and display scaling used for a UI change.
- List unverified platforms or states.
- Include no credentials, session data, or build output.
