# ramview — monitor gráfico de RAM (páginas de 4 KiB) — C++ / OpenGL 3.3

Ventana OpenGL que representa la **memoria RAM física de la máquina como una
cuadrícula**: cada celda es una **página de 4 KiB**. Los procesos del sistema
se leen de `/proc` (métrica **PSS**), se ordenan de mayor a menor consumo y van
**rellenando celdas en bandas verticales de izquierda a derecha** (cada columna
se llena de arriba a abajo, y las columnas avanzan hacia la derecha), con el
color de un mapa de calor (rojo = el más pesado, azul = los más ligeros). Los
datos se refrescan **cada segundo**.

> Este programa es la evolución de la cuadrícula 2D interactiva (`grid2d`):
> el visor genérico fue la base tecnológica; aquí la cuadrícula deja de ser un
> juguete y pasa a ser el mapa de la RAM real. El visor original queda
> congelado como snapshot autocontenible en `grid2d/` (historial: commits
> hasta `af58a18`, tag `grid2d-final`); se construye aislado con
> `cmake -S grid2d -B grid2d/build` y no forma parte del proyecto vivo.

## Características

- **Cuadrícula = RAM**: las dimensiones se calculan solas a partir de
  `MemTotal` de `/proc/meminfo`. Una máquina de 4 GiB produce 1.048.576
  celdas (4 GiB / 4 KiB); el techo de diseño son **512 GiB = 2^27 páginas**.
- **Sin menú**: arranca y abre la ventana directamente (necesita root y
  sesión gráfica).
- **Unidades honestas**: `/proc` entrega el PSS y `MemTotal` **en KiB**; el
  programa los usa crudos y solo divide entre 4 para obtener páginas. Los
  conversores `KiB = MiB × 1.024` y `KiB = GiB × 1.048.576` existen como
  rama de excepción por contrato y no se ejecutan nunca con `/proc` real.
- **Orden de pintado**: procesos ordenados por PSS descendente (empate: pid
  ascendente, para que el título no baraje procesos gemelos entre refescos).
  El más pesado ocupa la columna más a la izquierda, arrancando arriba.
- **Mapa de calor (jet)**: normalización lineal `pss / pss_máximo`; el máximo
  es siempre rojo intenso y los demás caen en proporción
  (azul → cian → verde → amarillo → rojo).
- **Relleno por rectángulos contiguos**: cada proceso es un intervalo de
  celdas, y un intervalo se descompone en como mucho 3 rectángulos
  (columna izquierda parcial + bloque de columnas completas + columna derecha
  parcial). Con ~500 procesos son ~1500
  quads: el mapa de calor entero cuesta una fracción de lo que costaba el
  relleno aleatorio celda a celda.
- **El relleno nunca desaparece al alejar**: si un lado de un rectángulo mide
  menos de 1 píxel, se extiende hasta 1 px exacto. Los solapes se resuelven
  por apilado: los procesos pesados se pintan al final y ganan.
- **Refresco en tiempo real**: un hilo de sondeo lee `/proc` cada segundo
  (un escaneo completo tarda 100-500 ms; si corriera en el hilo principal la
  ventana se congelaría). El hilo de render pregunta una vez por frame y solo
  re-sube el relleno cuando hay snapshot nuevo o cambió el zoom.
- **Título informativo**: `ramview — usados / total GiB — N procesos`; al pasar
  el ratón por encima de una celda asignada, el título añade
  `— nombre (pid) — X MiB`.
- **LOD en las líneas** (heredado del visor): paso cuantizado a 1, 2, 5, 10,
  20, 50… con tres niveles de brillo (0.35/0.60/1.00); los bordes de la grid,
  siempre visibles. En core profile el grosor de línea está limitado a 1 px:
  la jerarquía se expresa con brillo.
- **Pan y zoom**: arrastrar con el botón izquierdo; rueda hacia la posición
  del cursor. Límites de zoom: alejar hasta 100× la vista de encuadre;
  acercar hasta `min(fit/100, 1/64)` (64 px por página como suelo absoluto).
- **Render solo cuando algo cambia** (dirty flag + `glfwWaitEventsTimeout`).
- **Ctrl+C o Ctrl+Q** (o el botón X): salir. Ya no hay menú al que volver.

## Requisitos

- GCC 13+ / Clang 16+ (C++20: `std::format`, `std::source_location`).
- GLFW 3.x, GLEW y OpenGL 3.3 core (paquetes de desarrollo, vía pkg-config).
- Sesión gráfica (X11 o Wayland).
- **Root** para ver todos los procesos: `smaps_rollup` de procesos ajenos da
  EACCES sin `CAP_SYS_PTRACE`. Sin root el programa se niega a arrancar
  (salvo con los hooks de prueba, ver más abajo).

## Compilar y ejecutar

```sh
cmake -S . -B build && cmake --build build -j
sudo ./build/ramview
```

Build con sanitadores (ASan+UBSan):

```sh
cmake -S . -B build-san -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
cmake --build build-san -j
```

### Hooks de entorno (verificación sin sudo)

- `RAMVIEW_ALLOW_NONROOT=1`: omite el chequeo de root. Solo se verán los
  procesos del propio usuario (los ajenos salen sin datos de memoria y no
  pintan celdas).
- `RAMVIEW_PROC_ROOT=<dir>`: escanea un árbol `/proc` falso (la misma
  inyección que los tests de la fase 1).
- `RAMVIEW_GL_LIMITS=1`: imprime `GL_MAX_ELEMENTS_VERTICES` por stderr.

## Tests

Sin OpenGL, sin ventana, sin root:

```sh
ctest --test-dir build --output-on-failure    # 9 suites
ctest --test-dir build -R ram_layout -V       # una suite
```

| Suite | Qué cubre |
|---|---|
| `grid`, `gridlod`, `camera` | el modelo de cuadrícula, LOD y cámara (heredados) |
| `ram_layout` | orden descendente, contigüidad de spans, recorte por capacidad, celda→proceso |
| `units` | KiB→páginas (truncado), conversores MiB/GiB (rama de excepción), techo 512 GiB, dimensiones ~16:9 |
| `heatmap` | gradiente jet: extremos, cotas de banda, monotonicidad |
| `fillrects` | intervalo→≤3 rectángulos, teselado exacto sin huecos ni solapes |
| `fillgeom` | geometría coloreada: orden de apilado, clamp a 1 px, rebasing |
| `pipeline` | `/proc` falso → `scanOnce` → layout → geometría (integra `ramview_proc`) |

Los tests usan el helper `check()` propio (sin framework); las suites nuevas se
registran en `tests/CMakeLists.txt` con `add_test`.

## Arquitectura

```
src/scene/     Grid, GridLod, Camera2D, RamLayout   ← lógica pura, testeable
src/app/       Application, RamPoller, SignalHandler ← ventana + sondeo + señales
src/render/    Renderer, Shader, BuiltinShaders     ← TODO el OpenGL vive aquí
ramview/src/proc/  Parse, ProcScanner               ← fase 1 (compartida, no copiada)
```

- `ramview_core` = `src/scene/`: nunca incluye `<GL/glew.h>` ni GLFW. Todo el
  OpenGL está en `src/render/` y `src/app/Application.cpp`.
- `ramview_proc` compila las **mismas fuentes** de `ramview/src/proc/`
  (subproyecto de fase 1): una sola fuente de verdad para el lector de `/proc`.
  `ramview/` sigue construyéndose y testeando solo y nunca referencia a la raíz.
- Los shaders son cadenas raw embebidas en `src/render/BuiltinShaders.h` (no
  hay archivos `.glsl`).
- Tipos: `std::int64_t` para filas/columnas/pasos, `double` para cámara y
  proyección, `float` SOLO para vértices GPU rebaseados respecto a
  `scene::Origin` cerca de la cámara.

### Cómo funciona el pipeline RAM → píxeles

1. `RamPoller::scanOnce()` (hilo, cada 1 s) → `ScanResult` de fase 1:
   `ProcessInfo.pss` (KiB) + `MemInfo.memTotalKb` (KiB).
2. `scene::RamLayout::build(procs, memTotalKib)`:
   - capacidad = `memTotalKib / 4` truncada, topada a 2^27;
   - procesos ordenados desc por PSS (empate pid asc), descartados los
     sub-página (`pss < 4 KiB` → 0 celdas);
   - cada proceso recibe su intervalo contiguo `[firstCell, lastCell)` y su
     color `heatColor(pss / maxPss)`.
3. `scene::buildRamFillGeometry(layout, origin, upp)`: cada intervalo se
   descompone en ≤3 `CellRect` (columna-mayor: `col = idx/rows`,
   `filaArriba = idx%rows`, con la inversión `fila = rows-1-filaArriba`), cada
   rectángulo se emite como dos triángulos
   CCW con color intercalado `(x, y, r, g, b)`, extendido a 1 px mínimo si el
   zoom lo hace sub-píxel, y del proceso más liviano al más pesado.
4. `Renderer::uploadFill()` sube el VBO coloreado (atributo 0 = vec2 posición,
   atributo 1 = vec3 color); `draw()` pinta el relleno PRIMERO (blend, alfa
   0.9) y las líneas de la grid encima, como siempre.

### Por qué rectángulos y no el "punto de 1 px" heredado

El relleno aleatorio de `grid2d` era un patrón **disperso** (hash por celda):
solo agregando anclas `stride×stride` sobrevivía al zoom-out. El relleno RAM es
**contiguo por construcción** (un intervalo de páginas = ≤3 rectángulos), así
que la visibilidad al alejar se garantiza extendiendo cada rectángulo a 1 px
mínimo: mismo invariante ("nunca desaparece"), un orden de magnitud menos de
geometría y sin estado hash. El modo plano (flat) y el relleno por clic/
aleatorio desaparecieron con el menú: la cuadrícula ya no la pide el usuario.

## Git

- Trabajo directo sobre `main` (remoto `origin/main`).
- Mensajes en español, minúscula, `tipo: asunto` (`funcionalidad:`,
  `arreglo:`, `cambio:`, `documentación:`).
- `.gitignore` cubre `build/` y `build-san/` a cualquier profundidad
  (incluidos los de `ramview/`).

## ramview/ (subproyecto de fase 1)

Monitor de consola: lista el PSS de cada proceso ordenado descendente con
barras ASCII. Se construye y testa aislado:

```sh
cmake -S ramview -B ramview/build && cmake --build ramview/build -j
ctest --test-dir ramview/build          # suites: parse, scan, report
sudo ./ramview/build/ramview            # CLI (requiere root)
```

La GUI de la raíz consume sus fuentes `proc/` (ver Arquitectura); el CLI no
depende de la raíz en ninguna dirección.

## ramview-3D-test/ (demo 2D→3D)

Port a C++/OpenGL de la demo Three.js `'2d>3d/cubo2d-a-3d.html`: un cuadrado
2D se tumba en el mundo 3D, se extruye **hacia arriba** hasta volverse cubo
2×2×2 (el cuadrado queda como base del cubo) y gira **60° sobre el eje X**
como corrección final; la etapa 3 rota arrastrando desde esa pose (±90°
relativos, rango absoluto −30°…+150°) y la consola muestra un **medidor en
vivo del ángulo del eje X** (línea `\r`, el mismo escalar que se pinta).
Antes de abrir la ventana muestra un **menú de terminal** con dos demos:
`1` = cubo clásico, `2` = cuadrícula de N celdas (2–100) que se tumba como
piso y se extruye en columnas de altura decreciente (celda 1 la más alta),
con el mismo giro final. Subproyecto autocontenido —la raíz no lo
construye—, ventanas sin root y 6 suites aisladas:

```sh
cmake -S ramview-3D-test -B ramview-3D-test/build && cmake --build ramview-3D-test/build -j
ctest --test-dir ramview-3D-test/build    # suites: mat4, pose, secuencia, rotacion, cuadricula, menu
./ramview-3D-test/build/ramview-3D-test   # menú: 1 o 2 (+ nº de celdas)
```

Fórmulas, contrato de cámara y desviaciones intencionales del HTML:
`ramview-3D-test/README.md`.
