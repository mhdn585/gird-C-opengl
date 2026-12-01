# Cuadrícula 2D interactiva — C++ / OpenGL 3.3

Programa de terminal + ventana OpenGL que dibuja una cuadrícula 2D de líneas
blancas sobre fondo negro, con las dimensiones (filas × columnas) que el usuario
elige al arrancar. Permite desplazarse arrastrando el ratón y hacer zoom con la
rueda.

## Características

- Cuadrícula configurable: alto (filas) × ancho (columnas) de celdas de 1×1 unidad,
  con hasta **2.000.000.000.000 (2e12) celdas en total**.
- **El usuario elige el método antes de abrir la ventana**: el menú pregunta
  `¿Usar grid LOD? [s/n]`.
  - `s` → **LOD adaptativo**: las líneas se deciman al alejarse (el método
    descrito abajo).
  - `n` → **cuadrícula plana**: una línea por celda, siempre; la geometría se
    construye una sola vez y el zoom **no la recalcula ni la unifica**. Todas las
    líneas al mismo brillo (blanco).
- **LOD adaptativo (anti-fusión de líneas)**: el paso de la cuadrícula se
  recalcula por frame y se cuantiza a valores "bonitos" (1, 2, 5, 10, 20, 50…)
  para que dos líneas consecutivas estén siempre separadas al menos ~12 px en
  pantalla. Al alejarse, las líneas intermedias dejan de dibujarse (decimación)
  en lugar de solaparse y formar una masa gris. Cada línea vive en exactamente
  un nivel de detalle.
- **3 niveles de detalle por brillo** (solo con LOD): líneas del paso (gris),
  múltiplos de ×5 (gris claro) y múltiplos de ×25 (blanco puro). En OpenGL core
  profile el grosor de línea está limitado a 1 px, así que la jerarquía se
  expresa con brillo. El grosor de 1 px es "non-scaling": no crece con el zoom.
- Los **bordes** de la cuadrícula (x=0, x=cols, y=0, y=rows) se dibujan siempre,
  aunque no caigan en múltiplos del paso: nunca pierdes de vista el tamaño real.
- **Aritmética de 64 bits y vértices rebaseados**: filas/columnas, paso y cámara
  usan enteros/decomales de 64 bits, y los vértices se suben a la GPU
  **relativos a un origen junto a la cámara**. Sin ese rebase, un `float` a
  2.000.000.000.000 unidades de distancia no distingue celdas contiguas
  (la separación representable ahí es de ~131.072 unidades).
- **Render solo cuando algo cambia** (dirty flag + `glfwWaitEventsTimeout`): en
  reposo no se repinta, así que una vista grande no mantiene la GPU al 100 %.
- **Pan**: arrastrar con el botón izquierdo, como si fuera un mapa.
- **Zoom**: rueda del ratón hacia arriba acerca, hacia abajo aleja; el zoom se
  hace hacia la posición del cursor. Límites: alejar hasta 100× la vista de
  encuadre (fit); acercar hasta 100× el fit, pero garantizando como mínimo
  64 px por celda —en cuadrículas enormes el fit abarca millones de celdas por
  píxel y la cota relativa sola dejaría la celda invisible para siempre.
- **Relleno de celdas opcional** (se elige en el menú, antes de la ventana):
  - **Método 1 (clic derecho)**: cada clic pinta o des-pinta la celda bajo el
    cursor (toggle). La cuadrícula arranca vacía.
  - **Método 2 (aleatorio)**: el menú pide un porcentaje 1-100; cada celda se
    rellena de forma independiente con esa probabilidad (hash determinista por
    celda y semilla de sesión — funciona hasta 2e12 celdas sin almacenar nada).
  - El relleno es blanco semitransparente (alfa 0.45) y se dibuja **antes** que
    las líneas, que quedan siempre visibles encima.
  - **Resolución al alejar** (ambos métodos): *mosaico* (por defecto, bloques
    teselados `niceStep`, reconstrucciones solo en umbrales) o *punto 1px*
    (cada primitiva mide exactamente 1 px por mucho zoom-out; stride continuo
    `ceil(upp)` y re-construcción casi cada paso de zoom). Ver `scene::FillStyle`.
- **Ctrl+C**: cierra la ventana y vuelve al menú de la terminal (re-pregunta
  dimensiones y modo). Funciona tanto con la terminal enfocada (señal SIGINT)
  como con la ventana enfocada (tecla).
- **Ctrl+Q**: sale del programa por completo.
- Vista inicial: toda la cuadrícula visible y centrada (auto-ajuste con margen).
- Ventana redimensionable manteniendo la proporción (proyección ortográfica).
- El título de la ventana indica el modo y, con LOD, el paso actual:
  `— LOD: on — paso: 5` o `— LOD: off`; con relleno, añade
  `— relleno: clic (N)` o `— relleno: 30 %`, y cómo se está agregando:
  `— (bloque 5)` (mosaico) o `— (1px)` (punto exacto).

## Límites de celdas

| Qué | Límite | Dónde se comprueba |
|---|---|---|
| Filas y columnas | 1 … 2.000.000.000.000 cada una | `cli::MenuInput::acceptable` |
| **Celdas totales** (filas × columnas) | ≤ 2.000.000.000.000 (2e12) | `cli::MenuInput::totalWithinLimits` (compara por división para no desbordar) |
| Líneas en modo plano | ≤ 1.073.741.823 (lo que indexa un `GLsizei`) | `cli::MenuInput::validateMode` antes de abrir la ventana |
| Aviso de memoria en modo plano | > 1.000.000 líneas (≈16 MiB de vértices) | `cli::MenuInput::validateMode` (avisa, **no** corta) |

El tope de 2e12 celdas rige **para los dos modos**. Con LOD esas 2e12 celdas se
ven sin problema (se dibuja un centenar de líneas); sin LOD harían falta billones
de líneas, así que el menú lo corta con explicación en vez de dejar la ventana
colgada. Por encima del umbral de aviso pero por debajo del corte, se continua:
es lo que el usuario pidió al elegir el modo plano.

## Requisitos

- Linux con sesión gráfica (X11 o Wayland).
- G++ 13+ (o clang 16+) con soporte de C++20.
- CMake ≥ 3.16, pkg-config.
- GLFW 3.x, GLEW, Mesa/OpenGL 3.3 core — instalados en el sistema:

```sh
sudo apt install build-essential cmake pkg-config libglfw3-dev libglew-dev libgl-dev
```

## Compilar y ejecutar

```sh
cmake -S . -B build
cmake --build build -j
./build/grid2d
```

Al arrancar, el programa pregunta en la terminal —primero el tamaño, después el
método de cuadrícula, luego el relleno, y solo entonces abre la ventana:

```
=== Cuadrícula 2D (OpenGL) ===
Introduce las dimensiones de la cuadrícula ('q' para salir):
  Altura  (filas de celdas) [1-2000000000000]: 5
  Ancho   (columnas de celdas) [1-2000000000000]: 8
¿Cómo quieres la cuadrícula? (se elige antes de abrir la ventana):
  - LOD activado (s): las líneas se deciman al alejarse para no fundirse.
  - LOD desactivado (n): cuadrícula plana, una línea por celda siempre.
  Usar grid LOD? [s/n] (q sale): s
  ¿Rellenar celdas? [s/n] (q sale): s
¿Cómo quieres rellenar las celdas? (se elige antes de abrir la ventana):
  - Método 1 (1): clic derecho sobre una celda la pinta; otro clic la des-pinta.
  - Método 2 (2): relleno aleatorio; cada celda se rellena con la probabilidad
    que indiques (un numero del 1 al 100, interpretado como %).
  Método de relleno? [1/2] (q sale): 2
  Porcentaje de celdas a rellenar [1-100] (q sale): 30
¿Resolución del relleno al alejar? (se elige antes de abrir la ventana):
  - (1) Mosaico (por defecto): bloques teselados de 1 a 2.5 px;
    la geometria apenas se reconstruye al hacer zoom.
  - (2) Punto 1px: cada celda/bloque mide exactamente 1 px por
    mucho zoom out que se haga; la geometria se reconstruye
    practicamente en cada paso de zoom.
  Resolución del relleno? [1/2] (q sale): 1

Abriendo ventana: 5 filas x 8 columnas, modo adaptativo (LOD), relleno aleatorio (30 %), resolucion mosaico...
```

Con la ventana abierta:

| Acción              | Control                              |
|---------------------|--------------------------------------|
| Moverse por la cuadrícula | Arrastrar con el botón izquierdo |
| Acercar / alejar    | Rueda del ratón (hacia arriba / abajo) |
| Pintar/despintar una celda | **Clic derecho** (solo con método 1) |
| Volver al menú      | **Ctrl+C** (o botón X de la ventana) |
| Salir del programa  | **Ctrl+Q** (o `q` + Enter en el menú) |

## Tests

La lógica pura (geometría, cámara, validación) está aislada de OpenGL y se prueba
con CTest. Son **5 suites**; cada una imprime cuántas aserciones ejecutó (los
`check()` dentro de bucles cuentan una vez por línea de código, no por iteración):

```sh
ctest --test-dir build -V   # grid (11) · gridlod (66) · camera (25) · menu_input (60) · fill (70)
```

| Suite | Cubre |
|---|---|
| `grid` | modelo 64-bit, mundo en `double`, cuadrículas vacías (0×0, 0×n, n×0, n×n) |
| `gridlod` | `niceStep`/`computeStep` (incluidos los 4 casos límite del techo 2e12), niveles, bordes, invariantes, **rebasing**, geometría **plana** (paso fijo 1, sin decimar) |
| `camera` | fit/pan/zoom/aspect en `double`, límites de zoom, proyección con origen de rebasing, precisión a escala 2e12 |
| `menu_input` | `parseInteger` de 64-bit, rango por eje, tope de 2e12 celdas totales, `parseLodAnswer` (s/n/q/inválido) y `validateMode` en **ambos modos** |
| `fill` | `parseFillAnswer`/`parseFillMethod`/rango de %, toggle del estado de clics, determinismo/monotonía/densidad del hash por celda (incluidas coordenadas near 2e12), `cellRangeFor` con clamp y casos vacíos, triangulación y culling de `buildFillGeometry`, `screenToWorld` (clic→celda, Y invertida, precisión 1e12) |

## Arquitectura

```
src/
├── main.cpp            # menú de terminal + bucle de sesiones
├── cli/                # entrada y validación de dimensiones y del modo (sin GL)
│   └── MenuInput       #   - readDimensions / readLodMode / validateMode
├── app/                # ventana GLFW, callbacks y ciclo de vida
│   ├── Application     #   - orna ratón/teclado/señales con la cámara
│   │                   #   - elige builder plano/LOD, re-basea y re-sube solo al cambiar
│   ├── ExitReason      #   - Ctrl+C -> ReturnToMenu, Ctrl+Q -> Quit
│   └── SignalHandler   #   - SIGINT seguro (flag + poll; sin trabajo en el handler)
├── scene/              # logica pura de mundo, sin OpenGL (testeable)
│   ├── Grid            #   - modelo del pedido: filas x columnas de celdas (64-bit)
│   ├── LodMode         #   - enum Flat / Adaptive (decisión del menú)
│   ├── GridLod         #   - niceStep/computeStep/buildLodGeometry/buildFlatGeometry
│   ├── CellFill        #   - enum FillMode + ClickFillState (toggle) + hash aleatorio
│   │                   #   - cellRangeFor (culling) y buildFillGeometry (triángulos)
│   └── Camera2D        #   - pan/zoom/fit, unidades-por-píxel, matriz ortográfica
└── render/             # todo el estado OpenGL vive aquí (RAII)
    ├── Shader          #   - compilación/enlace con mensajes de error legibles
    ├── BuiltinShaders  #   - GLSL embebido (pos -> clip, color uniforme)
    └── Renderer        #   - 3 pares VAO/VBO de líneas + 1 de relleno (GL_TRIANGLES
                        #     con blend, dibujado antes que las líneas)
```

Flujo: `main` lee dimensiones → lee el modo (`readLodMode`) → lo valida
(`validateMode`) → lee el relleno (`readFillChoice`) → construye `Grid` →
`Application` abre la ventana. Cada frame se
consulta `computeStep(camera.unitsPerPixel())`; si el paso cambia (o hay que
re-basear el origen), se regeneran los vértices y `Renderer` los re-sube. En modo
plano la geometría se construye una vez y sólo cambia el origen de rebasing cuando
la precisión lo pide. Al cerrar, `ExitReason` decide si volver al menú o terminar.

### Cómo funciona el LOD

```
upp = unidades_del_mundo_por_pixel (zoom)          # Camera2D
paso = stepFor(grid, upp)                          # 1,2,5,10,20,50...
     = max(niceStep(12 * upp), niceStep(celda_min_por_presupuesto))
       # 12 px = separacion minima en pantalla entre lineas consecutivas
       # presupuesto: como mucho kMaxLodLinesPerAxis lineas por eje (geometria
       # completa, no se culla a la vista)
nivel(x) = super si x % 25*paso == 0 o x es borde
         = major si x %  5*paso == 0
         = minor en el resto
```

Al alejar, cuando las líneas del nivel actual empezarían a separarse menos de
12 px, el paso sube de peldaño (1→2→5→10→…) y las líneas intermedias dejan de
dibujarse: n celdas pequeñas se convierten en 1 celda del nivel superior en vez
de aplastarse en una masa. El paso mínimo es 1 celda (no se subdividen las
celdas al acercar; son la unidad semántica definida por el usuario), salvo en
cuadrículas extremadamente alargadas (un eje de miles de millones de celdas),
donde el presupuesto de líneas por eje impone un suelo —es el precio de construir
la geometría entera en vez de cullarla a la vista—. La aritmética es entera sobre
posiciones de celdas, sin epsilon flotantes.

Nota de implementación: el grosor de línea en core profile está limitado a 1 px
en Mesa, por lo que la jerarquía de niveles se expresa por brillo (0.35, 0.60,
1.00). Se activa MSAA 4x para suavizar.

### Cuadrícula plana (LOD desactivado)

`scene::buildFlatGeometry` genera **una línea por celda** — `(filas+1)` horizontales
más `(columnas+1)` verticales — y no recibe el zoom como parámetro: la geometría es
la misma acerques o alejes, y se sube a la GPU una única vez con `GL_STATIC_DRAW`.
No hay decimación ni 3 niveles: todas las líneas van al mismo brillo (blanco).

### Relleno de celdas (el "GL_QUADS" en core profile)

La cuadrícula se sigue dibujando con `GL_LINES`; el relleno añade un cuarto buffer
VAO/VBO en `Renderer` que se dibuja con `glDrawArrays(GL_TRIANGLES, ...)`: como
`GL_QUADS` **ya no existe en el core profile 3.3** (y `glBegin`/`glEnd` tampoco),
cada celda se emite como **dos triángulos** — `(v0,v1,v2)` y `(v0,v2,v3)` con las
esquinas en orden circular—, que es topológicamente el mismo quad.

- **Orden de dibujo**: primero el relleno (blanco con alfa 0.45 y `GL_BLEND`
  activado solo en ese pase), después las líneas: lo dibujado después pinta encima
  (no hay depth buffer en 2D), así que la estructura de la cuadrícula nunca queda
  tapada.
- **Método 1 (clic)**: el botón derecho traduce pantalla→mundo con
  `Camera2D::screenToWorld`, hace `floor` para obtener `(col, fila)` y llama a
  `ClickFillState::toggle` (pintar/despintar). Coste O(clics). Al alejar hasta
  que la celda mide menos de 1 px, cada clic se dibuja como un bloque de
  `stride` celdas: un clic nunca desaparece por zoom.
- **Método 2 (aleatorio)**: sin estado — `randomFilled(col, fila, semilla, %)` es
  un hash `splitmix64` sobre la coordenada: O(1) memoria, estable al hacer pan y
  válido hasta 2e12 celdas. Solo se materializan (culling) las celdas del rango
  visible. Cuando la celda mide menos de 1 px o el rango no cabe en el presupuesto
  de vértices (`kMaxFillCellsPerUpload`), el patrón se dibuja **agregado en
  bloques** `stride × stride` (anclas en múltiplos absolutos del stride, decisión
  heredada de su celda ancla): la densidad se conserva y **ninguna zona rellena
  desaparece jamás** por alejar la cámara o por tamaño de la cuadrícula (la regla
  antigua —no pintar bajo 1 px— dejaba la vista en negro: era un error de diseño).
- Los vértices del relleno, igual que las líneas, son `float` **relativos al
  origen de rebasing**; al re-basear se re-sube también el relleno.

El coste es literal: 12×16 son 30 líneas, 1000×1000 son 2002 líneas (~32 KB) y
1.2M×1.2M son 2.4M líneas (~37 MB). Ese es el precio de ver cada celda siempre. Por
eso el menú avisa por encima de 1.000.000 de líneas y corta cuando ni siquiera un
`GLsizei` podría indexar el buffer (con LOD, en cambio, hasta 2e12 celdas se ven sin
problema porque solo se dibuja un centenar de líneas).

### Precisión: 64 bits y rebasing

Tres capas trabajan con 64 bits y una con 32, cada una donde aporta:

| Capa | Tipo | Por qué |
|---|---|---|
| `Grid` (filas/columnas), `GridLod` (paso, posiciones) | `std::int64_t` | 2e12 no cabe en `int`; el paso también necesita 64 bits |
| `Camera2D` (centro, `unitsPerPixel`, matriz) | `double` | a 1e12, un `float` sólo distingue saltos de ~131.072 unidades: el pan y el ancla de zoom se volverían locos |
| Vértices en la GPU | `float` | GLSL 3.3 core no tiene doubles nativos |

Para que el `float` de la GPU no sea el cuello de botella, los vértices no se
almacenan en coordenadas absolutas de mundo sino **relativas a un origen**
(`scene::Origin`) situado en la celda más cercana al centro de la cámara:

```
vertice = (posicion_de_mundo - origin)   # double -> float, magnitudes pequenas
matriz  = ortho(center - origin, ...)    # calculada en double, convertida a float
```

Mientras la cámara no se aleje demasiado de ese origen, pan y zoom sólo tocan la
matriz (un uniform por frame): **no se recalcula ni re-sube geometría**. Si la
deriva supera el presupuesto de precisión (`max(media_pantalla, espaciado · 2^17)`),
se re-basea: se elige un origen nuevo y se vuelven a subir los mismos vértices. En
una cuadrícula de 1×2e12 esto mantiene las líneas separadas aunque el borde derecho
esté a dos billones de unidades del origen del mundo.
