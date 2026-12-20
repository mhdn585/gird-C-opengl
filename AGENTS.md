# AGENTS.md

## What this is

C++20 interactive 2D grid viewer: terminal menu + GLFW window, OpenGL 3.3 core.
Binary `grid2d`. README, code comments and terminal UI strings are all in
Spanish — keep edits consistent with that.

- **Idioma:** los agentes deben responder al usuario en el chat **en español**.
- `README.md` (español) is the user-facing doc; when behavior changes, update it
  in the same session (the history pairs each `funcionalidad:`/`arreglo:` commit
  with a `documentación:` follow-up touching README and this file).

## Commands

```sh
cmake -S . -B build && cmake --build build -j        # configure+build (Release is the default build type)
ctest --test-dir build --output-on-failure           # all 5 suites: grid, gridlod, camera, menu_input, fill
ctest --test-dir build -R gridlod -V                 # single suite
cmake --build build-san -j && ctest --test-dir build-san --output-on-failure   # ASan+UBSan
./build/grid2d                                        # app: needs an X11/Wayland session
```

- If `build-san/` doesn't exist (fresh clone), configure it first with
  `cmake -S . -B build-san -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g"`.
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
- The 2e12 total-cells cap (`MenuInput::kMaxTotalCells` in `cli/MenuInput.h`) is
  checked by division (`rows <= kMaxTotalCells / cols`), never by multiplication,
  to avoid int64 overflow. Preserve that pattern.
- LOD: the geometry step is `stepFor(grid, upp) = max(niceStep(max(1, upp*12)),
  niceStep(minStepForBudget(grid)))` (`scene/GridLod`); steps quantize to
  1,2,5,10,20,50,… capped at `kStepCeiling`. The budget floor (≤
  `kMaxLodLinesPerAxis` lines per axis, division-checked) exists because geometry
  is built whole, not culled to the view; `Application::needsRebuild` must compare
  against `stepFor` (same function), never against `computeStep` alone. Each line
  lives in exactly one level; grid borders always render at the super level; step
  never goes below 1 (cells are the user-defined unit).
- Camera zoom limits are asymmetric on purpose (`Camera2D::fit`): zoom-out is
  100× the fit; zoom-in is `min(fit/100, 1/64)` — the absolute floor (64 px per
  cell) matters because with a huge grid fit/100 alone never lets a cell reach
  1 px, and the wheel dead-ends on a gray mass.
- Flat mode (`LodMode::Flat`): geometry is built once as `GL_STATIC_DRAW` and must
  stay independent of zoom — no decimation, one brightness for all lines. The
  1-line-per-cell cost hits a physical cap (`kMaxLinesPerBuffer` = (2³¹−1)/2 lines,
  see `flatLineCount`/`flatGeometryBytes` in `scene/GridLod`); exceeding it is
  rejected in the menu (`MenuInput::validateMode`) *before* the window opens, not
  at runtime — keep that pre-check when touching flat mode.
- Cell fill (`scene/CellFill`, `FillMode`): emitted as **two GL_TRIANGLES per
  cell/block**, not `GL_QUADS` — that primitive was removed from core profile 3.3,
  do not "fix" it back. The fill pass draws before the lines (white, `kFillAlpha`
  blend) so lines stay on top. **The definitive aggregation method is the 1-px
  dot**: filled zones must NEVER vanish due to zoom-out or grid size.
  `computeFillStride` uses a CONTINUOUS `stride = ceil(upp)` (doubled only if the
  anchors would exceed `kMaxFillCellsPerUpload`, checked by division) and
  `fillQuadWidth = min(stride, max(upp, 1))` cells, so every primitive is
  exactly 1 screen pixel at any zoom-out; blocks inherit the decision of their
  absolute-multiple anchor cell (`splitmix64` hash — never materialize state for
  the whole grid). Consequences by design, not bugs: the fill geometry re-uploads
  on almost every zoom step while cells are sub-pixel (at rest nothing is
  touched), and the anchor pattern re-rolls across integer changes. Do NOT
  reintroduce `niceStep` quantization, the old `kMaxUppForRandomFill` empty-geometry
  gate, or a second "mosaic" style — the menu no longer asks.

## Runtime gotchas

- Dirty-flag rendering: repaint only when `dirty_` is set; the loop blocks in
  `glfwWaitEventsTimeout(0.25)` — the 0.25 s wake-up exists so the main loop can
  poll the SIGINT flag, so don't "fix" it into a continuous 60 Hz loop: weak
  drivers (e.g. crocus, `GL_MAX_ELEMENTS_VERTICES=3000`) SIGABRT when
  re-rasterizing big flat grids.
- The SIGINT handler must only set an atomic flag that the main loop polls
  (async-signal-safe). `sigaction` is deliberately installed without `SA_RESTART`
  so Ctrl+C also breaks the menu's blocking `getline` — don't add `SA_RESTART`.
  Exit semantics: Ctrl+C (or SIGINT) → `ExitReason::ReturnToMenu`; Ctrl+Q →
  `Quit`. With the *window* focused, Ctrl+C arrives as a GLFW key event, not a
  signal, and is handled in `Application::handleKey`.
- `glLineWidth` is capped at 1 px in Mesa core profile; LOD hierarchy is expressed by
  brightness (0.35/0.60/1.00), not line width.

## Verification conventions

- GUI behavior is verified e2e with `xdotool` + `xwd` + ffmpeg pixel analysis.
  When scripting, locate windows by PID (`xdotool search --pid`) — X11 window IDs
  get reused between runs and a stale synthetic keypress can kill the next case's
  window. Note: the WM trims the client area (~1266x668 for the requested
  1280x720) and the camera fits the *initial* framebuffer — derive pixel math
  from a reference screenshot, not from the requested window size.

## Git

- Work happens on `main` (remote `origin/main`; no branches/PR flow yet).
- Commit messages are Spanish, lowercase, `tipo: asunto` — the types seen in
  history: `funcionalidad:`, `arreglo:`, `cambio:`, `documentación:`.
- `.gitignore` covers `build/` and `build-san/` with patterns that match at any
  depth, so `ramview/build/` and `ramview/build-san/` are ignored too — never
  commit build output.

## ramview/ (subproyecto aislado — fase 1 del monitor de RAM)

- Program C++20/console that reads `/proc` and reports per-process **PSS**
  (sorted desc, ASCII bars). NO OpenGL, NO GLFW, no dependency on `grid2d`;
  the root `CMakeLists.txt` must not reference it (and it must not reference
  the root). Requires **root to run** (`smaps_rollup` of others: EACCES);
  without it, exit 1.
- Isolated build/test:
  `cmake -S ramview -B ramview/build && cmake --build ramview/build -j`;
  `ctest --test-dir ramview/build` (suites: parse, scan, report). Tests are
  root-free by design: pure parsers fed with embedded fixtures + a fake `/proc`
  tree under `/tmp`. Keep the `/proc` root path injectable (`scanProcesses(procRoot)`).
- `/proc` quirks encoded in `src/proc/`: exact key match `Pss:` vs `Pss_Dirty:`;
  kernel threads have a readable rollup with NO `Pss:` lines → real 0 (not an
  error); `comm` in `stat` may contain spaces/parens → anchor at last `)`;
  never trust `dirent::d_type` in procfs; a process dying mid-scan is normal
  (skip, don't crash).

## 2d>3d/ — ZONA CONGELADA: no tocar, no leer, no preguntar

- Experimento futuro del usuario (HTML + Three.js) que se desarrollará SOLO
  cuando él dé la orden explícita. Hasta entonces, para los agentes no existe:
  NO modificar nada ahí dentro, NO leer sus archivos al explorar el repo, NO
  proponer cambios/integraciones sobre él, NO preguntarle al usuario sobre él,
  NO commitearlo TODAVÍA. Está sin trackear por ahora, no excluido: cuando el
  usuario dé la orden, se trabaja ahí y se comitea normal. NO añadirlo al
  `.gitignore` (no es basura de build, es código futuro).
- Única excepción: el nombre lleva `>`, así que si algún comando necesita
  mencionarlo, citar SIEMPRE (`'2d>3d'`) o bash lo toma como redirección.
