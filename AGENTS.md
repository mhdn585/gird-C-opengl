# AGENTS.md

## What this is

`ramview`: monitor gráfico de la RAM del sistema. C++20, ventana GLFW + OpenGL
3.3 core. La cuadrícula ES la RAM física (1 celda = 1 página de 4 KiB, capacidad
derivada de `MemTotal`, sin menú ni entrada de dimensiones); los procesos se
leen de `/proc` cada segundo y rellenan celdas ordenadas por PSS descendente con
color de mapa de calor. Evolución directa del visor `grid2d` (el binario, el
`project()` de CMake y la librería se renombraron: `ramview`, `ramview_core`,
`ramview_proc`). README, comentarios y UI en español — mantener la coherencia.

- **Idioma:** los agentes deben responder al usuario en el chat **en español**.
- `README.md` (español) is the user-facing doc; when behavior changes, update it
  in the same session (the history pairs each `funcionalidad:`/`arreglo:` commit
  with a `documentación:` follow-up touching README and this file).
- El menú terminal de `grid2d` (dimensiones, LOD s/n, relleno) **ya no existe**:
  el programa abre la ventana directo. Ctrl+C/Ctrl+Q/X = salir (no hay menú al
  que volver; `ExitReason` conserva los tres motivos solo como información).
  Única excepción en el repo: el subproyecto `ramview-3D-test/` **sí** abre un
  menú de terminal (elección de demo) antes de crear su ventana.

## Commands

```sh
cmake -S . -B build && cmake --build build -j        # configure+build (Release default)
ctest --test-dir build --output-on-failure           # 9 suites: grid, gridlod, camera, ram_layout, units, heatmap, fillrects, fillgeom, pipeline
ctest --test-dir build -R fillgeom -V                # single suite
cmake --build build-san -j && ctest --test-dir build-san --output-on-failure   # ASan+UBSan
sudo ./build/ramview                                  # app: root + sesión gráfica
cmake -S grid2d -B grid2d/build && cmake --build grid2d/build -j && ctest --test-dir grid2d/build  # snapshot legado, aislado (5 suites)
cmake -S ramview-3D-test -B ramview-3D-test/build && cmake --build ramview-3D-test/build -j && ctest --test-dir ramview-3D-test/build   # demo 2d→3d, aislado (6 suites)
```

- Si `build-san/` no existe: `cmake -S . -B build-san -DCMAKE_BUILD_TYPE=Debug
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g"`.
  Sesión verde = ambos árboles (`build/` y `build-san/`) compilan sin warnings
  y pasan `ctest`.
- Tests headless y sin root; el *configure* exige glfw3/glew/gl (pkg-config)
  porque el target `ramview` también se configura. No hay lint/format ni CI.
- Hooks de entorno SOLO para verificación sin sudo (no documentar como flujo
  normal): `RAMVIEW_ALLOW_NONROOT=1` (salta el chequeo de root; se ven solo los
  procesos propios), `RAMVIEW_PROC_ROOT=<dir>` (árbol /proc falso),
  `RAMVIEW_GL_LIMITS=1`.

## Build gotchas

- `-Wall -Wextra -Wpedantic -Werror` global: cualquier warning rompe el build.
  Ojo con `std::llceil` (no existe en std) y con initializer_list que mezcla
  `long long` y `std::int64_t` (`{1LL, kMaxCapacityPages}` no compila).
- Requires GCC 13+ / Clang 16+ (`std::format`, `std::source_location`).
- No test framework: cada `tests/test_*.cpp` es un exe standalone con su helper
  `check()`; registrar suites en `tests/CMakeLists.txt` vía `add_test`.
  `test_pipeline` compila además `../src/app/RamPoller.cpp` (es código sin GL).

## Architecture boundaries (enforced by convention, not tooling)

- `ramview_core` = `src/scene/` (Grid, GridLod, Camera2D, RamLayout): pure,
  nunca `<GL/glew.h>` ni GLFW — eso mantiene los suites headless. Todo el
  OpenGL vive en `src/render/` + `src/app/Application.cpp`.
- `ramview_proc` = **las mismas fuentes** de `ramview/src/proc/` compiladas por
  el CMake raíz (no es una copia). Dirección única: la raíz referencia a
  `ramview/`; `ramview/` nunca referencia a la raíz y sigue construyéndose y
  testeando aislado (`cmake -S ramview -B ramview/build && ctest --test-dir
  ramview/build`; suites parse, scan, report).
- Choque de nombres al grepuear: el proyecto aislado `ramview/` repite los
  nombres `ramview` y `ramview_core` para sus propios targets. El binario de la
  GUI es `build/ramview` (raíz); `ramview/build/ramview` es la fase 1 de
  consola. El `ramview_core` de la raíz = `src/scene/`; el de `ramview/` =
  proc + report.
- `grid2d/src/` duplica nombres de archivo Y símbolos de la raíz (`Grid.cpp`,
  `Camera2D.cpp`, `Application.cpp`, `stepFor`…): un grep topa ahí primero y se
  puede editar el legado por error. Los hits en `grid2d/` son código muerto
  salvo que la tarea mencione explícitamente el snapshot; editar solo `src/`.
- Includes relativos a `src/` (`#include "scene/RamLayout.h"`); los de proc/
  relativos a `ramview/src/` (`#include "proc/ProcScanner.h"`).
- Shaders embebidos como raw strings en `src/render/BuiltinShaders.h` — no hay
  `.glsl` en disco.

## RAM-layout invariants — do not "simplify" these away

- **Unidades**: `/proc` da PSS y MemTotal **en KiB**; el camino bueno es solo
  `pss / 4` con **truncado** vía `pagesFromKib` (procesos < 4 KiB = 0 celdas,
  intencional). Ejemplo canónico: 4 GiB = 4.194.304 KiB ÷ 4 = **1.048.576
  celdas**. Si en algún prompt o informe aparece "262.144 páginas para 4 GiB",
  es el error de un prompt histórico (dividió los KiB de 1 GiB, no el total):
  no mover nunca código ni tests hacia ese número.
  `kibFromMib`/`kibFromGib` son la **rama de excepción por contrato**: testeadas
  y muertas a propósito — no "integrarlas" al flujo normal ni borrarlas.
- Capacidad topada a **512 GiB = 2^27 páginas** (`kMaxCapacityPages`); si la
  máquina pasa de ahí se recorta la vista. El span que no cabe entero se
  recorta, los siguientes se descartan (`droppedByCapacity`).
- **Contigüidad**: spans ordenados desc por PSS (empate: pid asc — estabilidad
  del hover entre refescos), sin huecos ni solapes desde la celda 0. La celda
  k-ésima está en **orden COLUMNA-mayor** (`col = idx/rows`, `filaArriba =
  idx%rows`, `fila = rows-1-filaArriba` en `spanRects`/`cellIndexAtWorld`: la
  página 0 arriba-izquierda, cada columna se llena de arriba a abajo y las
  columnas avanzan de izquierda a derecha → **bandas verticales**). No cambiar
  el sentido sin ajustar las dos funciones a la vez (deben ser inversas).
- **≤3 rectángulos por span** (columna izquierda parcial + bloque de columnas
  completas como UN rect + columna derecha parcial). Emitir el bloque columna a
  columna reventaría el presupuesto en grids de miles de columnas.
- **El relleno nunca desaparece al alejar** (regla heredada, mecanismo nuevo):
  cada lado de rectángulo se extiende a `unitsPerPixel` exacto si mide < 1 px
  (`buildRamFillGeometry`), y los spans se emiten del **más liviano al más
  pesado** para que en el solape del clamp gane el grande. No reintroducir el
  sistema de anclas hash `splitmix64`/`computeFillStride`: era para el relleno
  aleatorio DISPERSO, que ya no existe; los intervalos RAM son contiguos.
- Geometría coloreada: vértices **intercalados (x,y,r,g,b)**, dos triángulos
  CCW por rect (GL_QUADS no existe en core 3.3 — no "arreglarlo"), atributos 0
  y 1 con stride 20 en `Renderer::uploadFill`. Alfa del relleno 0.9 (subido
  desde el 0.45 blanco: el mapa de calor necesita saturación; las líneas van
  encima opacas).

## Precision & LOD invariants (heredadas de grid2d — siguen vigentes)

- Types are load-bearing: `std::int64_t` para filas/columnas/pasos, `double`
  para cámara y proyección, `float` solo para vértices GPU **rebaseados**
  respecto a `scene::Origin` cerca de la cámara. Nunca estrechar ni quitar el
  rebasing.
- LOD: `stepFor(grid, upp) = max(niceStep(max(1, upp*12)),
  niceStep(minStepForBudget(grid)))`; presupuesto ≤ `kMaxLodLinesPerAxis` por
  eje **comprobado por división** (nunca multiplicar: desborda int64).
  `Application::needsRebuild` compara contra `stepFor`, no contra
  `computeStep`. Bordes siempre al nivel super; paso ≥ 1.
- Zoom asimétrico a propósito (`Camera2D::fit`): out 100× el fit; in
  `min(fit/100, 1/64)` — el suelo de 64 px/celda importa en grids enormes.

## Runtime gotchas

- **Hilo de sondeo (`RamPoller`)**: escanea `/proc` cada 1 s fuera del hilo de
  render (un scan completo tarda 100-500 ms; en el hilo principal congelaría la
  ventana). Modelo PULL: `Application::run()` pregunta `takeNewerThan(seq)` una
  vez por frame; nunca callbacks hacia GLFW desde el hilo (no es thread-safe).
  El escaneo corre SIN la mutex; solo el intercambio final la toma.
- Dirty-flag rendering: repaint solo con `dirty_`; el bucle bloquea en
  `glfwWaitEventsTimeout(0.25)` — el tick despierta para ver la señal SIGINT y
  el snapshot del poller. No convertirlo en bucle continuo 60 Hz: drivers
  débiles (crocus, `GL_MAX_ELEMENTS_VERTICES=3000`) SIGABRT re-rasterizando
  grids grandes.
- El relleno se re-sube solo si hay snapshot nuevo, cambió `unitsPerPixel` o se
  re-baseó el origen (`fillDirty_`/`fillUpp_`); en reposo no se toca nada.
- SIGINT handler: solo levanta un flag atómico (async-signal-safe). `sigaction`
  sin `SA_RESTART` a propósito (despierta la espera bloqueante de inmediato).
  Con la ventana enfocada, Ctrl+C llega como tecla GLFW, no como señal
  (`Application::handleKey`).
- `glLineWidth` tope 1 px en Mesa core: la jerarquía LOD es por brillo
  (0.35/0.60/1.00), no por grosor.

## Verification conventions

- GUI verificada e2e con `xdotool` + `xwd` + ffmpeg pixel analysis. Localizar
  la ventana **por PID** (`xdotool search --pid`): los window IDs se reutilizan
  entre carreras. **`xwd` usa `-out` (no `-outfile`)** y xwd→rgb24 con
  `ffmpeg -f rawvideo -pix_fmt rgb24` + ffprobe para las dimensiones.
- WM recorta el área cliente (~1266x668 para 1280x720 pedido) y la cámara hace
  fit al framebuffer INICIAL — derivar cuentas de píxel de una captura de
  referencia, no del tamaño pedido.
- Sin sudo valerse de `RAMVIEW_ALLOW_NONROOT=1` (propios procesos: el heatmap
  se ve igual, con menos spans). Señal de vida del poller en e2e: el título
  cambia solo entre capturas (uso de RAM fluctúa) — con el cursor SOBRE la
  cuadrícula el título lo cambia el hover, no el poller (falso positivo);
  mantén el ratón fuera de la ventana al medir.
- Verificación mínima de una sesión: `build/` y `build-san/` verdes (9 suites),
  `ramview/` aislado verde (3 suites), y una captura e2e analizada por píxeles.
  Si se tocó la demo: `ramview-3D-test/` aislado verde (6 suites) con su e2e.

## Git

- Work happens on `main` (remote `origin/main`; no branches/PR flow yet).
- Commit messages are Spanish, lowercase, `tipo: asunto` — the types seen in
  history: `funcionalidad:`, `arreglo:`, `cambio:`, `documentación:`.
- `.gitignore` covers `build/` and `build-san/` with patterns that match at any
  depth, so `ramview/build/`, `ramview/build-san/` and `grid2d/build/` are
  ignored too — never commit build output.

## grid2d/ (snapshot legado — no tocar)

- Copia congelada del visor `grid2d` (extraída de `af58a18`, antes de la poda):
  su propio `CMakeLists.txt` autocontenible (`project(grid2d)`, 5 suites), su
  README de la época y su doc de agentes como `AGENTS.legacy.md` (NO son
  instrucciones vigentes).
- Reglas: inmutable — no portarle cambios de ramview, no "modernizarlo", no
  enlazarlo desde el CMake raíz (misma dirección única que `ramview/`: la raíz
  no lo construye ni lo referencia). Se compila aislado solo si el usuario pide
  algo de esa versión.
- El original byte-a-byte vive en el tag `grid2d-final` (`af58a18`); el
  directorio es la copia navegable.

## 2d>3d/ — solo REFERENCIA HTML congelada (el port vive en ramview-3D-test/)

- Demo Three.js (`cubo2d-a-3d.html`, commit `5cdb1d2`): el usuario activó su
  port a C++/OpenGL, pero el HTML queda como referencia de comportamiento
  intocable — no modificarlo, no "mejorarlo", no añadirle archivos.
- El nombre lleva `>`, así que citarlo SIEMPRE (`'2d>3d'`) o bash lo toma como
  redirección.

## ramview-3D-test/ — port activo de la demo (subproyecto independiente)

- Autocontenido como `grid2d/` y `ramview/`: la raíz no lo construye ni lo
  referencia. Build/test aislado: `cmake -S ramview-3D-test -B
  ramview-3D-test/build && cmake --build ramview-3D-test/build -j && ctest
  --test-dir ramview-3D-test/build` (6 suites: mat4, pose, secuencia,
  rotacion, cuadricula, menu). Ejecutable sin root; abre MENÚ DE TERMINAL
  primero (1 = cubo, 2 = cuadrícula de N celdas; sin stdin útil sale con
  rc≠0 — para e2e pasar stdin con `printf '2\n9\n' |`; NO usar `stdbuf` con
  los binarios `-san`, rompe el LD_PRELOAD de ASan).
- El comportamiento lo dicta el HTML, SALVO las desviaciones intencionales
  (pedidas explícitamente — NO revertirlas citando la demo): extrusión hacia
  **arriba** con la base fija (`pos.y = +altura/2`, el cuadrado es la cara
  inferior), cámara 3D subiendo `5·e` (no `6·e`) CON OBJETIVO QUE SUBE AL
  CENTRO DEL CUBO (`(0, lado/2, 0)` → cubo centrado exacto en pantalla),
  rotación de etapa 3 pivotando en el centro del cubo (`T·G·S`, no `G·T·S`),
  el GIRO FINAL DE 60° sobre X como tercera fase automática en ambas opciones
  (`FaseSecuencia::Giro`, `kAnguloGiro = π/3`, cámara quieta durante el giro,
  sin la línea roja del ejemplo) y la pose neutra del arrastre SEMBRADA en
  esos 60° (`Rotacion::sembrar`, clamp ±π/2 RELATIVO a la base), y la opción 2
  del menú, que no existe en el HTML. Lo demás: cuadrado de 220 px exactos en
  frente (`d = LADO·H/(TAM·2·tan(fov/2))`, identidad fijada por `test_pose`),
  tumbado (0,9 s) → extrusión (1,2 s) → giro (0,9 s), `easeInOutQuad`, Euler
  orden `XYZ` de Three.js (Rx·Ry·Rz), arrastre 0,008 rad/px con lerp
  `min(1, dt·12)`. Cualquier "simplificación" de esas fórmulas/tiempos rompe
  la fidelidad: consultar la demo antes de cambiarlas.
- Opción 2: cuadrícula con la misma huella (lado 2 = 220 px) de factorización
  exacta casi cuadrada (`estructuraCuadricula`: 12→4×3, primos→franja N×1),
  cada celda sube como prisma con alturas lineales **2,0 → 0,25** en orden
  fila-mayor desde arriba-izquierda (celda 1 la más alta). Lógica pura en
  `scene/Cuadricula`; la malla de barras solo se re-sube si cambia
  `Secuencia::progresoExtrusion()` (composición de matrices por modo vive en
  `Demo::pintar`, el renderer consume matrices ya compuestas).
- Sin texto en pantalla: la píldora blanca (250×52 px, abajo-centro) es el
  botón y la etiqueta de etapa va en el TÍTULO de la ventana; ÚNICA excepción
  de "salida de texto": el **medidor del eje X en stdout** (línea viva `\r`,
  1 decimal con signo; lee el mismo escalar que `pintar()` —`rotacion_.x()` en
  etapa 3, `estado().rotGrupoX` en la secuencia— y solo emite cuando hubo
  frame nuevo, nada en reposo; rangos −90° tumbado, +60° giro, −30/+150° en el
  arrastre). Desviaciones completas en `ramview-3D-test/README.md`.
- Sus líneas blancas caen en bordes de píxel exactos: para medirlas por píxeles
  usar umbral < 130 (cobertura MSAA ~50 %), no 200.
