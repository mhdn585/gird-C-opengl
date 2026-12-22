# ramview-3D-test — port C++/OpenGL de la demo `cubo2d-a-3d.html`

Demo interactiva que traduce **desde cero** (sin Three.js) el experimento
`'2d>3d/cubo2d-a-3d.html`: un cuadrado 2D vive frente a la cámara; al pulsar
el botón se tumba en el mundo 3D y se extruye hasta convertirse en cubo
2×2×2, que luego se rota arrastrando con el ratón. Todo son líneas blancas
1 px sobre fondo negro, sin caras, igual que la referencia.

Subproyecto **autocontenido e independiente**: la raíz no lo construye ni lo
menciona en su `CMakeLists.txt`; no enlaza con `ramview_core` ni con ninguna
librería del proyecto principal. Patrón de `grid2d/` y `ramview/`.

## Compilar, probar y ejecutar

```sh
cmake -S ramview-3D-test -B ramview-3D-test/build && cmake --build ramview-3D-test/build -j
ctest --test-dir ramview-3D-test/build --output-on-failure   # 4 suites: mat4, pose, secuencia, rotacion
./ramview-3D-test/build/ramview-3D-test                       # ventana 1280x720, no requiere root
```

Con sanitizadores:

```sh
cmake -S ramview-3D-test -B ramview-3D-test/build-san -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
cmake --build ramview-3D-test/build-san -j && ctest --test-dir ramview-3D-test/build-san
```

## Etapas y controles

| Etapa | Qué se ve | Qué hacer |
|---|---|---|
| 1 | Cuadrado de 220 px, centrado 40 px sobre el centro | Clic en la píldora o `Espacio`: inicia la transición |
| 2 | Transición automática: tumbado (0,9 s) + extrusión (1,2 s) | Nada — el botón queda bloqueado («…») |
| 3 | Cubo 2×2×2 | Arrastrar para rotar; clic/`Espacio` reinicia a etapa 1 |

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
- Easing de ambas fases: `easeInOutQuad`; la cámara sube `3·e` unidades durante
  el tumbado (pose frontal → pose 3D, pitch ≈ 21° a 720p). El HTML usa altura 6:
  se bajó deliberadamente a 3 para ver la extrusión hacia arriba en ángulo raso.
- Extrusión: la caja nace achatada (`scale.y = 0,001`) y crece hacia **arriba**
  (`position.y = +altura/2`): su cara inferior queda clavada en y=0, donde está
  el plano — el cuadrado es la **base** del cubo. (El HTML la hacía colgar hacia
  abajo con la tapa fija; corrección pedida explícitamente, no revertir citando
  la demo.)
- Rotación etapa 3: el cubo **no** rota solo; arrastre con sensibilidad
  0,008 rad/px, límite de X ±π/2 y suavizado `min(1, dt·12)` por frame. El
  pivote es el centro geométrico del cubo (modelo `T·G·S` en vez de `G·T·S`
  del HTML): gira sobre sí y la base se despega del suelo al inclinarlo.

## Estructura

```
src/scene/   Mat4, CamPose, Geometria, Secuencia, Rotacion — PUROS, sin GL,
             cubiertos por tests/test_* (headless, exe standalone + check())
src/render/  ShaderGL (RAII), RenderGL (VAOs de aristas + píldora) y Shaders.h
src/main.cpp GLFW 3.3 core, bucle dirty-flag con glfwWaitEventsTimeout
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
captura con `xwd -out` y análisis de píxeles sobre PPM. En etapa 1 el contorno
del cuadrado mide 220 ± 1 px centrado en (W/2, H/2 − 40) (líneas a coberturas
MSAA ~50 %: medir con umbral < 130), la píldora mide 250 px, y los títulos de
las tres etapas salen del HTML al pie de la letra. Firma de la extrusión
corregida: en etapa 3 el bbox de líneas queda **por encima de la fila del
suelo** (~H/2; centroides ±180 px más alto que el antiguo cubo colgante) y un
arrastre mueve el centroide solo pocos píxeles (pivote central).
