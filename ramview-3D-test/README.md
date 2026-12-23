# ramview-3D-test — port C++/OpenGL de la demo `cubo2d-a-3d.html`

Demo interactiva que traduce **desde cero** (sin Three.js) el experimento
`'2d>3d/cubo2d-a-3d.html`: un cuadrado 2D vive frente a la cámara; al pulsar
el botón se tumba en el mundo 3D y se extruye hacia arriba hasta convertirse
en cubo 2×2×2 —el cuadrado queda como **base**—, que luego se rota arrastrando.
Un **menú de terminal** antes de abrir la ventana ofrece dos demos: opción 1,
la del HTML; opción 2, una **cuadrícula de N celdas (2–100)** que se tumba
como piso y se extruye en columnas de altura **decreciente** (celda 1 la más
alta). Todo son líneas blancas 1 px sobre fondo negro, sin caras.

Subproyecto **autocontenido e independiente**: la raíz no lo construye ni lo
menciona en su `CMakeLists.txt`; no enlaza con `ramview_core` ni con ninguna
librería del proyecto principal. Patrón de `grid2d/` y `ramview/`.

## Compilar, probar y ejecutar

```sh
cmake -S ramview-3D-test -B ramview-3D-test/build && cmake --build ramview-3D-test/build -j
ctest --test-dir ramview-3D-test/build --output-on-failure   # 6 suites: mat4, pose, secuencia, rotacion, cuadricula, menu
./ramview-3D-test/build/ramview-3D-test                       # ventana 1280x720, no requiere root
printf '2\n9\n' | ./ramview-3D-test/build/ramview-3D-test     # opción 2 por stdin (sin tty)
```

Con sanitizadores:

```sh
cmake -S ramview-3D-test -B ramview-3D-test/build-san -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g" -DCMAKE_BUILD_TYPE=Debug
cmake --build ramview-3D-test/build-san -j && ctest --test-dir ramview-3D-test/build-san
```

> **Trampa**: `stdbuf` (usado en los e2e para desbufferizar) inyecta su
> propio `LD_PRELOAD` y rompe los binarios ASan («ASan runtime does not come
> first»). Para el smoke sanitizado, lanza el binario sin `stdbuf`.

## Menú y etapas

Antes de crear la ventana, la terminal pregunta: `1` = cubo clásico (la del
HTML), `2` = cuadrícula. Con `2` pide además el **número de celdas** (entero
2–100; se re-pregunta lo inválido; si el stdin se cierra sin selección, el
programa sale con error ≠ 0 **sin abrir ventana**). Luego, para ambas demos:

| Etapa | Qué se ve (op. 1 / op. 2) | Qué hacer |
|---|---|---|
| 1 | Cuadrado de 220 px / cuadrícula 2D de la **misma huella** subdividida en N celdas, centrado 40 px sobre el centro | Clic en la píldora o `Espacio`: inicia la transición |
| 2 | Tumbado (0,9 s) + extrusión (1,2 s): la figura se tumba como piso y crece hacia arriba | Nada — el botón queda bloqueado («…») |
| 3 | Cubo 2×2×2 / N prismas de altura decreciente | Arrastrar para rotar; clic/`Espacio` reinicia a etapa 1 |

`Ctrl+C` / `Ctrl+Q` / cerrar ventana: salir. La **etiqueta de etapa y el texto
del botón viven en el título de la ventana** (OpenGL core no tiene texto sin
atlante de fuentes; ver desviaciones).

## Matemática: fidelidad a la demo y desviaciones intencionales

- Cámara: perspectiva fov 45°, near 0,1, far 1000; `up = (0,1,0)`; orden de
  Euler `XYZ` de Three.js (matriz = Rx·Ry·Rz) para el grupo.
- Distancia frontal `d = LADO·H / (TAM·2·tan(fov/2))` con `H` = alto del
  framebuffer: hace que el lado de 2 unidades mida **exactamente TAM = 220 px**
  (lo fija `test_pose`: `lado · pxPorUnidad == 220`).
- `offY = (H/2 − cy)/pxPorUnidad = 40·LADO/TAM` — invariante al tamaño de
  ventana: el cuadrado siempre queda 40 px sobre el centro.
- Easing de ambas fases: `easeInOutQuad`; la cámara sube `5·e` unidades y su
  **objetivo** sube del suelo (−offY) al centro geométrico del cubo
  `(0, lado/2, 0)`: la pose 3D mira desde arriba (pitch ≈ 24,7° a 720p) y el
  cubo queda **exactamente centrado** en pantalla. Desviación intencional del
  HTML (altura 6 y lookAt fijo en el suelo, que dejaba el cubo ~150 px sobre
  el centro).
- Extrusión: la caja nace achatada (`scale.y = 0,001`) y crece hacia **arriba**
  (`position.y = +altura/2`): su cara inferior queda clavada en y=0, donde está
  el plano — el cuadrado es la **base** del cubo. (El HTML la hacía colgar hacia
  abajo con la tapa fija; corrección pedida explícitamente, no revertir citando
  la demo.)
- Rotación etapa 3: el cubo **no** rota solo; arrastre con sensibilidad
  0,008 rad/px, límite de X ±π/2 y suavizado `min(1, dt·12)` por frame. El
  pivote es el centro geométrico del cubo (modelo `T·G·S` en vez de `G·T·S`
  del HTML): gira sobre sí y la base se despega del suelo al inclinarlo. En la
  opción 2 el bloque de prismas gira alrededor del centro del volumen
  `(0, kAlturaCeldaMax/2, 0)`.
- Opción 2 (sin equivalente en el HTML): `estructuraCuadricula(N)` da la
  factorización exacta más cuadrada (12→4×3, primos→franja N×1, cols ≥ rows);
  `alturasCeldas(N)` es una rampa lineal de **2,0 a 0,25** en el orden de la
  cuadrícula (fila-mayor desde arriba-izquierda del plano 2D: la celda 1 la
  más alta, la N la más baja). La cuadrícula ocupa la misma huella que el
  cuadrado (lado 2 = 220 px) y cada celda sube como prisma con la base clavada
  en y=0; durante la extrusión la malla de barras se re-sube solo si cambia el
  progreso (`Secuencia::progresoExtrusion()`), en reposo cero trabajo GL.

## Estructura

```
src/scene/   Mat4, CamPose, Geometria, Cuadricula, Menu, Secuencia, Rotacion
             — PUROS, sin GL, cubiertos por tests/test_* (headless, exe
             standalone + check(); el menú se prueba con istringstream)
src/render/  ShaderGL (RAII), RenderGL (VAOs de aristas + píldora) y Shaders.h
src/main.cpp GLFW 3.3 core, bucle dirty-flag con glfwWaitEventsTimeout;
             composición de matrices de modelo por modo (pintar)
```

## Desviaciones documentadas (imposibles o deliberadas)

- **Texto**: el botón y la etiqueta de etapa de la demo son DOM; aquí el botón
  es una píldora blanca dibujada (misma posición: abajo-centro, 250×52 px,
  margen 40) sin glifos, y el texto va al título de la ventana.
- **Cursores** `grab`/`grabbing` colapsan en un solo `POINTING_HAND`
  (GLFW no tiene esas formas).
- El CSS `#boton.activo` (rojo) está **muerto en la demo** (el JS nunca añade
  la clase): no se porta.
- Las fórmulas usan píxeles del **framebuffer**; en pantallas HiDPI la demo
  CSS mediría 220 px lógicos ≠ 220 físicos, aquí es 220 físicos siempre.
- El arrastre se limita a la ventana (GLFW) frente al `pointermove` global
  del `window` en la demo.

## Verificación e2e

Patrón del repo: ventana localizada **por PID** (`xdotool search --pid`),
captura con `xwd -out` y análisis de píxeles sobre PPM (umbral < 130 por MSAA
~50 %; excluir la píldora: banda inferior de 140 px × 270 px). Firmas medidas:

- **Etapa 1** (ambas opciones): contorno de 220 ± 1 px centrado en (W/2,
  H/2 − 40); en opción 2 se añaden las líneas internas (~+900 px blancos con
  3×3) sin mover la huella, y el título indica celdas y reparto («Cuadrícula
  de 9 celdas (3×3)»).
- **Etapa 3 opción 1**: cubo **centrado** — centroide a ~10 px de (W/2, H/2) —
  con la base ~115 px bajo el centro. El arrastre mueve el centroide ~10 px
  (pivote central).
- **Etapa 3 opción 2**: escalera decreciente — con 7×1, el tope de líneas del
  tercio izquierdo queda ~155 px más alto que el del derecho; con 3×3 la
  diferencia es menor (~33 px) porque el apilado fila-mayor compensa perspectiva.
- El menú re-pregunta lo inválido (probar con `printf 'x\n2\n101\n9\n'`) y el
  título de etapa 3 aparece tras ~2,1 s.
