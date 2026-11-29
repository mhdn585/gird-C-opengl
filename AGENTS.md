# AGENTS.md

## What this is

C++20 interactive 2D grid viewer: terminal menu + GLFW window, OpenGL 3.3 core.
Binary `grid2d`. README, code comments and terminal UI strings are all in
Spanish — keep edits consistent with that.

- **Idioma:** los agentes deben responder al usuario en el chat **en español**.

## Commands

```sh
cmake -S . -B build && cmake --build build -j        # configure+build (Release is the default build type)
ctest --test-dir build --output-on-failure           # all 5 suites: grid, gridlod, camera, menu_input, fill
ctest --test-dir build -R gridlod -V                 # single suite
cmake --build build-san -j && ctest --test-dir build-san --output-on-failure   # ASan+UBSan
./build/grid2d                                        # app: needs an X11/Wayland session
```

- `build-san/` is a Debug build configured with
  `-DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g"`.
  Done means both `build/` and `build-san/` compile clean and pass `ctest`.
- Tests run headless, but CMake *configure* always requires the glfw3/glew/gl dev
  packages (via pkg-config) because the `grid2d` target is also configured.
- There is no lint/format tooling and no CI.

## Build gotchas

- `-Wall -Wextra -Wpedantic -Werror` is set globally: any warning fails the build.
- Requires GCC 13+ / Clang 16+ (`std::format`, `std::source_location`).
- No test framework: each `tests/test_*.cpp` is a standalone exe linking
  `grid2d_core`, with a `check()` helper; register new suites in
  `tests/CMakeLists.txt` via `add_test`.

## Architecture boundaries (enforced by convention, not tooling)

- `grid2d_core` = `src/scene/` + `src/cli/`: pure logic, must never include
  `<GL/glew.h>` or GLFW. That is what keeps the suites headless-testable. All OpenGL
  lives in `src/render/` (plus `src/app/Application.cpp`).
- Includes are relative to `src/`: `#include "scene/Grid.h"`.
- Shaders are embedded raw strings in `src/render/BuiltinShaders.h` — there are no
  `.glsl` files on disk.

## Precision & LOD invariants — do not "simplify" these away

- Types are load-bearing: `std::int64_t` for rows/cols/step, `double` for camera and
  projection math, `float` for GPU vertices only because they are rebased relative to
  `scene::Origin` near the camera. Never narrow these or drop the rebasing — at 2e12
  units a float can't distinguish adjacent cells.
- The 2e12 total-cells cap is checked by division (`rows <= kMaxTotalCells / cols`),
  never by multiplication, to avoid int64 overflow. Preserve that pattern.
- LOD: `computeStep = max(1, niceStep(12 * unitsPerPixel))`; steps quantize to
  1,2,5,10,20,50,… Each line lives in exactly one level; grid borders always render at
  the super level; step never goes below 1 (cells are the user-defined unit).
- Flat mode (`LodMode::Flat`): geometry is built once as `GL_STATIC_DRAW` and must
  stay independent of zoom — no decimation, one brightness for all lines.
- Cell fill (`scene/CellFill`, `FillMode`): emitted as **two GL_TRIANGLES per cell**,
  not `GL_QUADS` — that primitive was removed from core profile 3.3, do not "fix" it
  back. The fill pass draws before the lines (white, `kFillAlpha` blend) so lines stay
  on top; the random pattern deliberately skips drawing when `unitsPerPixel > 1`
  (sub-pixel fog rule) and its per-cell decision is a seed-stable `splitmix64` hash —
  never materialize state for the whole grid.

## Runtime gotchas

- Dirty-flag rendering (`glfwWaitEventsTimeout` + repaint only on change) is a fix,
  not a micro-optimization: weak drivers (e.g. crocus, `GL_MAX_ELEMENTS_VERTICES=3000`)
  SIGABRT when re-rasterizing big flat grids at 60 Hz. Don't switch to continuous
  rendering.
- The SIGINT handler must only set an atomic flag that the main loop polls
  (async-signal-safe). Ctrl+C → return to menu; Ctrl+Q → quit. `sigaction` is
  deliberately installed without `SA_RESTART` so Ctrl+C also breaks the menu's
  blocking `getline` — don't add `SA_RESTART`.
- `glLineWidth` is capped at 1 px in Mesa core profile; LOD hierarchy is expressed by
  brightness (0.35/0.60/1.00), not line width.

## Verification conventions

- GUI behavior is verified e2e with `xdotool` + `xwd` + ffmpeg pixel analysis.
  When scripting, locate windows by PID (`xdotool search --pid`) — X11 window IDs
  get reused between runs and a stale synthetic keypress can kill the next case's
  window. Note: the WM trims the client area (~1266x668 for the requested
  1280x720) and the camera fits the *initial* framebuffer — derive pixel math
  from a reference screenshot, not from the requested window size.
- The design invariants that were previously tracked in `tasks/` are now encoded in
  this file (see "Precision & LOD invariants" and "Runtime gotchas").

## Git

- `master` has no commits yet; `git log` / `git diff HEAD` will fail until the first
  commit exists. Only ignore rule: `build/`, `build-san/`.
