# ramview-3D-test — port C++/OpenGL de la demo `cubo2d-a-3d.html`

Demo interactiva que traduce **desde cero** (sin Three.js) el experimento
`'2d>3d/cubo2d-a-3d.html`: un cuadrado 2D vive frente a la cámara; al pulsar
el botón se tumba en el mundo 3D, se extruye hacia arriba hasta convertirse
en cubo 2×2×2 —el cuadrado queda como **base**—, gira 60° sobre el eje X como
corrección final y luego se rota arrastrando.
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
| 2 | Tumbado (0,9 s) + extrusión (1,2 s) + **giro 60° sobre X** (0,9 s): la figura se tumba como piso, crece hacia arriba y se inclina; la cámara queda en su pose 3D durante el giro | Nada — el botón queda bloqueado («…») |
| 3 | Cubo 2×2×2 / N prismas **inclinados 60° sobre X** | Arrastrar para rotar **desde esa pose** (límite ±90° relativos al giro); clic/`Espacio` reinicia a etapa 1 |

`Ctrl+C` / `Ctrl+Q` / cerrar ventana: salir. La **etiqueta de etapa y el texto
del botón viven en el título de la ventana** (OpenGL core no tiene texto sin
atlante de fuentes; ver desviaciones).

### Medidor del eje X en consola

Además del título, la terminal muestra una **línea viva** (`\r`) con el ángulo
del cubo sobre el eje X en grados absolutos, 1 decimal y signo explícito
(`Eje X:  +60.0°`). Lee el **mismo escalar que `pintar()`** aplica a `rotacionX`
—`rotacion_.x()` en etapa 3, `estado().rotGrupoX` en las fases automáticas—, así
no puede discrepar del dibujo ni durante el lerp del arrastre. Emite solo cuando
hubo frame nuevo (el repaint es su reloj): 0→−90° durante el tumbado, 0→+60° en
el giro, y −30°…+150° durante el arrastre (topes del clamp ±π/2 relativo a la
base sembrada); en reposo no escribe nada. Es el análogo en texto del indicador
`Ángulo actual: …°` que el ejemplo HTML del pedido llevaba en su panel DOM.

## Matemática: fidelidad a la demo y desviaciones intencionales

- Cámara: perspectiva fov 45°, near 0,1, far 1000; `up = (0,1,0)`; orden de
  Euler `XYZ` de Three.js (matriz = Rx·Ry·Rz) para el grupo.
- Distancia frontal `d = LADO·H / (TAM·2·tan(fov/2))` con `H` = alto del
  framebuffer: hace que el lado de 2 unidades mida **exactamente TAM = 220 px**
  (lo fija `test_pose`: `lado · pxPorUnidad == 220`).
- `offY = (H/2 − cy)/pxPorUnidad = 40·LADO/TAM` — invariante al tamaño de
  ventana: el cuadrado siempre queda 40 px sobre el centro.
- Easing de las tres fases: `easeInOutQuad`; la cámara sube `5·e` unidades y su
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
- **Giro final de 60° (tercera fase automática; no existe en el HTML, pedido
  explícito — NO revertir citando la demo)**: tras la extrusión, `Secuencia`
  entra en la fase `Giro` (`kDurGiro = 0,9 s`, `easeInOutQuad`, `kAnguloGiro =
  π/3`) e inclina el elemento sobre el eje X alrededor de SU propio centro
  (el mismo pivote del arrastre; techo hacia la cámara, en el sentido del
  `rotation.x` positivo del ejemplo HTML, que usaba 20°). La cámara no se
  mueve: ya está en su
  pose 3D desde el handoff. Al heredar el control, `Demo` siembra
  `Rotacion::sembrar(60°)`: los 60° son la **pose neutra del arrastre**
  (handoff sin saltos), el límite ±π/2 se mide relativo a esa base (rango
  absoluto −30°…+150°) y el
  reinicio la devuelve a 0. A diferencia del ejemplo NO se dibuja la línea
  roja del eje: la demo mantiene su estética de líneas blancas.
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
  margen 40) sin glifos, y el texto va al título de la ventana. Con el giro
  añadido, la etiqueta de la fase `Giro` es nueva y la de etapa 3 ya no es el
  literal del HTML (anuncia la inclinación de 60°).
- **Cursores** `grab`/`grabbing` colapsan en un solo `POINTING_HAND`
  (GLFW no tiene esas formas).
- El CSS `#boton.activo` (rojo) está **muerto en la demo** (el JS nunca añade
  la clase): no se porta.
- El medidor del eje X que el ejemplo HTML imprimía en su panel DOM vive aquí
  en **stdout** (la demo C++ no pinta texto en pantalla): línea viva `\r`, ver
  sección «Menú y etapas».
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
  ya con los 60° aplicados (medido 2026-12, umbral 130, coordenadas raíz con
  origen de ventana (5,29)): bbox del cubo recto (233,473,534,745) frente al
  inclinado (236,490,533,746) — a 60° el canto superior apenas se mueve y el
  inferior baja ~17 px, y la cuenta de píxeles de línea cae de ~1450 a ~1160.
  El arrastre mueve el centroide ~10 px (pivote central).
- **Fase de giro (señales medidas)**: entre t≈2,0 s y t≈3,0 s tras el `Espacio`
  la silueta se comprime hacia abajo mientras el medidor recorre 0→+60; los
  frames de reposo de etapa 3 dan el mismo perfil (solo cambia el panel del
  escritorio: excluir x<300 px de las comparaciones de root). Prueba de
  cancelación: partiendo del techo +150, arrastrar 327 px hacia arriba
  (150° a 2,18 px/°) recupera el bbox del cubo recto
  (±2 px) — confirma los 60° exactos del seed y del cierre del giro. En opción
  2 los títulos «Giro de corrección…» y «columnas inclinadas 60°» aparecen en
  sus ventanas de tiempo.
- **Etapa 3 opción 2**: escalera decreciente — con 7×1, el tope de líneas del
  tercio izquierdo queda ~155 px más alto que el del derecho; con 3×3 la
  diferencia es menor (~33 px) porque el apilado fila-mayor compensa perspectiva.
- **Medidor del eje X (stdout, medido 2026-12)**: el log (valores separados por
  `\r`, parsear con `Eje X:\s*([+-]\d+\.\d)`) arranca en 0.0, alcanza −90.0 en
  el tumbado, aterriza en +60.0 exacto al terminar el giro, y responde al
  arrastre: drag de +200 px satura en +150.0 y uno de 373 px hacia arriba
  (−171°, con recorrido de sobra para el margen de 90°) satura en −30.0; tras
  1,5 s de reposo el log deja de crecer. El smoke `-san` emite los valores sin
  reportes. Nota: `grep -c` cuenta líneas y todo el medidor es UNA línea: usa
  `grep -oc`/parseo por `\r`.
- El menú re-pregunta lo inválido (probar con `printf 'x\n2\n101\n9\n'`) y el
  título de etapa 3 aparece tras ~3,0 s (0,9 + 1,2 + 0,9; antes del giro, ~2,1 s).
