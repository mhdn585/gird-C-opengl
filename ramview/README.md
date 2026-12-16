# ramview — consumo de RAM por proceso (PSS)

Fase 1 del monitor visual de RAM: lee `/proc` y lista el consumo de memoria de
todos los procesos del sistema, **ordenado por PSS** (Proportional Set Size)
descendente, con barra ASCII proporcional. Es un subproyecto **aislado**: el
`CMakeLists.txt` de la raíz (grid2d) no lo referencia y él no depende de nada
del proyecto original (ni OpenGL, ni GLFW).

## Por qué PSS

El RSS cuenta cada página compartida entera en todos los procesos que la mapean
(la suma de RSS pasa del total de la RAM). El PSS divide las páginas
compartidas entre sus dueños, así que **la suma de los PSS de todos los
procesos sí es una medida honesta de la RAM ocupada**. Es la métrica con la que
la fase 2 pintará la cuadrícula.

## Compilar y ejecutar

```sh
cmake -S ramview -B ramview/build && cmake --build ramview/build -j   # compilar
sudo ./ramview/build/ramview                                          # ejecutar
```

Requiere **root**: los campos `Pss` de `/proc/<pid>/smaps_rollup` solo son
legibles para el dueño del proceso o con `CAP_SYS_PTRACE`. Sin root el programa
avisa y sale con código 1 (y `2` si le pasas argumentos desconocidos).

Unidad interna: kB (como los entrega el kernel); en pantalla, base 1024
(`1024 kB = 1.0 MB`).

## Qué se lee de /proc (kernel 4.14+, verificado en 6.12)

| Fuente | Campos usados |
| --- | --- |
| `/proc/<pid>/smaps_rollup` | `Pss`, `Rss`, `Pss_Anon`, `Pss_File`, `Pss_Shmem`, `Private_Clean/Dirty`, `Shared_Clean/Dirty`, `Swap`, `SwapPss` |
| `/proc/<pid>/smaps` (fallback) | suma de `Pss:` por VMA si no hay rollup |
| `/proc/<pid>/status` | `PPid`, `Uid` (real), `State`, `Threads`, `VmSize` |
| `/proc/<pid>/stat` | `utime`, `stime`, `starttime` (jiffies; comas y paréntesis en `comm` manejados anclando en el último `)`) |
| `/proc/<pid>/comm`, `/proc/<pid>/cmdline` | nombre y línea de comandos (NUL → espacios) |
| `/proc/meminfo` | `MemTotal`, `MemAvailable` (denominador del %MEM) |

Casos límite contemplados: hilo del kernel (rollup sin líneas `Pss` ⇒ PSS 0
real, no error); proceso muerto a mitad de scan (se omite y se cuenta como
desaparecido); proceso sin permiso de lectura (aparece con `—` en las columnas
de memoria y nunca se inventa un valor).

## Estructura

```
ramview/
├── src/
│   ├── main.cpp                  # check de root + orquestación (one-shot)
│   ├── proc/ProcessInfo.h        # ficha de proceso (memoria en kB)
│   ├── proc/Parse.{h,cpp}        # parseo PURO de los textos de /proc
│   ├── proc/ProcScanner.{h,cpp}  # E/S: recorre /proc y construye las fichas
│   └── report/ConsoleReport.{h,cpp} # ScanResult → texto (puro)
└── tests/                        # exe standalone + check(), patrón del repo
```

Los tres módulos (`Parse`, `ProcScanner`, `ConsoleReport`) tienen la E/S
restringida al escáner: parsers e informe son funciones puras que se testean
con fixtures, sin root y sin tocar el `/proc` real.

## Pruebas

```sh
ctest --test-dir ramview/build --output-on-failure
# suites: parse (fixtures reales de kernel 6.12) · scan (árbol /proc falso en
# /tmp) · report (orden, unidades, %, barra, casos degenerados)
```

Con ASan+UBSan:

```sh
cmake -S ramview -B ramview/build-san -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
cmake --build ramview/build-san -j && ctest --test-dir ramview/build-san --output-on-failure
```

## Ejemplo de salida (sin sudo; los procesos ajenos salen con `—`)

```
ramview — consumo de RAM por proceso (métrica: PSS)
  2026-12-16 16:30:37
  220 procesos · MemTotal 5.71 GB · MemAvailable 3.52 GB

    PID USUARIO        ST  HILOS         PSS   %MEM        ANON        FILE       SHMEM        SWAP    CPU(s)  MAPA  NOMBRE
    ...
   2602 mhdn            S     89    333.1 MB   5.7%    248.9 MB     80.0 MB      4.3 MB        0 kB     383.3     █  firefox-esr
   2313 mhdn            S     27    313.5 MB   5.4%    246.4 MB     62.2 MB      4.8 MB        0 kB     107.2     █  opencode
  Total: 1.73 GB de PSS con datos (30.3 % de MemTotal)  ·  mayor: firefox-esr (pid 2602) 333.1 MB
  Top 5: 1. firefox-esr 333.1 MB · 2. opencode 322.0 MB · ...
```

## Siguiente fase (pendiente)

Usar la tecnología de cuadrícula de grid2d (`grid2d_core` + `src/render/`) para
representar visualmente el PSS de cada proceso: celda ≈ X MB según el zoom,
relleno con los triángulos ya existentes y refresco en tiempo real. El contrato
de datos de esa fase es este `ProcessInfo`.
