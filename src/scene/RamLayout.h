#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "scene/GridLod.h"  // Origin (el relleno se rebasa igual que las líneas)

namespace scene {

// ---------------------------------------------------------------------------
// Modelo RAM -> cuadrícula (lógica pura, sin /proc ni OpenGL).
//
// La cuadrícula ES la RAM física: una celda == una página de 4 KiB. El
// escáner de /proc entrega PSS y MemTotal YA EN KiB, así que el camino
// normal es solo `pss_kib / 4` (truncado). Los conversores de MiB/GiB son
// la RAMA DE EXCEPCIÓN: existen solo por contrato ("si /proc diera otra
// unidad"), y si nunca se ejecutan, así debe ser (ver tests).
// ---------------------------------------------------------------------------

/// Tamaño de página de memoria del hardware, en KiB.
inline constexpr std::uint64_t kPageKib = 4;

/// Techo de RAM a graficar: 512 GiB en KiB (1 GiB = 1.048.576 KiB).
inline constexpr std::uint64_t kMaxRamKib = 512ULL * 1'048'576ULL;

/// Capacidad máxima de la cuadrícula: 512 GiB / 4 KiB = 2^27 páginas.
inline constexpr std::int64_t kMaxCapacityPages = 134'217'728LL;

/// Rama de excepción: MiB -> KiB (KiB = MiB × 1.024). No debería ejecutarse
/// nunca con /proc real; testeada para cumplir el contrato de conversión.
[[nodiscard]] constexpr std::uint64_t kibFromMib(std::uint64_t mib) noexcept {
    return mib * 1024ULL;
}

/// Rama de excepción: GiB -> KiB (KiB = GiB × 1.048.576). Mismo aviso que
/// kibFromMib: camino muerto a propósito si /proc responde en KiB.
[[nodiscard]] constexpr std::uint64_t kibFromGib(std::uint64_t gib) noexcept {
    return gib * 1'048'576ULL;
}

/// KiB -> páginas de 4 KiB, TRUNCANDO hacia abajo (política acordada):
/// procesos con PSS < 4 KiB (sub-página) no ocupan celda, igual que en la
/// realidad. Con enteros truncados la suma jamás desborda la capacidad.
[[nodiscard]] constexpr std::int64_t pagesFromKib(std::uint64_t kib) noexcept {
    return static_cast<std::int64_t>(kib / kPageKib);
}

/// Capacidad de la cuadrícula a partir de MemTotal (en KiB): páginas
/// truncadas, recortada al techo de 512 GiB.
[[nodiscard]] std::int64_t capacityForMemKib(std::uint64_t memTotalKib) noexcept;

/// Dimensiones de la cuadrícula para una capacidad dada. Proporción ~16:9
/// (como la ventana): cols = ceil(sqrt(capacidad · 16/9)), rows para cubrir.
/// cols <= capacidad para no diluir grids minúsculas.
struct GridDims {
    std::int64_t cols = 0;
    std::int64_t rows = 0;
};

[[nodiscard]] GridDims gridDimsForCapacity(std::int64_t capacity) noexcept;

/// Color del mapa de calor (gradiente jet: azul -> cian -> verde -> amarillo
/// -> rojo). Componentes 0-255.
struct HeatRgb {
    unsigned char r = 0;
    unsigned char g = 0;
    unsigned char b = 0;
};

/// Mapa de calor clásico para value normalizado [0,1] (0 = azul, 1 = rojo).
/// Se clampea la entrada. Las cuatro bandas son continuas en las cotas.
[[nodiscard]] HeatRgb heatColor(double value) noexcept;

/// Un proceso medido, en la unidad canónica del programa: KiB.
struct RamProcess {
    std::int64_t pid = 0;
    std::string name;
    std::uint64_t pssKib = 0;
};

/// Intervalo de celdas contiguo que ocupa un proceso. La celda k-ésima de la
/// grid (orden COLUMNA-mayor: cada columna se llena de arriba a abajo, y las
/// columnas avanzan de izquierda a derecha) es la página k-ésima de la memoria
/// asignada: el proceso más pesado arranca en la celda 0 (esquina SUPERIOR
/// izquierda). firstCell inclusivo, lastCell exclusivo; pages == last-first.
struct ProcessSpan {
    std::int64_t pid = 0;
    std::string name;
    std::uint64_t pssKib = 0;
    std::int64_t pages = 0;
    std::int64_t firstCell = 0;
    std::int64_t lastCell = 0;
    HeatRgb color{};
};

/// Asignación completa proceso -> celdas, ordenada de mayor a menor PSS
/// (desempate por pid ascendente: el título bajo el cursor no baraja
/// procesos gemelos entre refescos). Contigua por construcción: no hay
/// huecos entre spans consecutivos y el total cabe en la capacidad.
class RamLayout {
public:
    RamLayout() = default;

    /// Construye la layout desde procesos YA en KiB y la RAM total (KiB).
    /// Descarta procesos sub-página (0 celdas), recorta el último span que
    /// no cabe entero y cuenta como "dropped" los que no colocan ni una
    /// celda. `maxPssKib` es el PSS del proceso más pesado (referencia de
    /// la normalización lineal del color: pss / max).
    static RamLayout build(std::vector<RamProcess> processes, std::uint64_t memTotalKib);

    [[nodiscard]] std::int64_t capacity() const noexcept { return capacity_; }
    [[nodiscard]] const GridDims& dims() const noexcept { return dims_; }
    [[nodiscard]] std::int64_t usedPages() const noexcept { return usedPages_; }
    [[nodiscard]] std::uint64_t maxPssKib() const noexcept { return maxPssKib_; }
    [[nodiscard]] std::size_t droppedByCapacity() const noexcept { return dropped_; }
    [[nodiscard]] const std::vector<ProcessSpan>& spans() const noexcept { return spans_; }

    /// Índice dentro de spans() del proceso dueño de la celda `cell`
    /// (orden columna-mayor), o -1 si la celda está libre.
    /// Búsqueda binaria: los spans están ordenados y son contiguos.
    [[nodiscard]] std::int64_t spanIndexAt(std::int64_t cell) const noexcept;

private:
    std::int64_t capacity_ = 0;
    GridDims dims_{};
    std::int64_t usedPages_ = 0;
    std::uint64_t maxPssKib_ = 0;
    std::size_t dropped_ = 0;
    std::vector<ProcessSpan> spans_;
};

/// Rectángulo de celdas [col0..col1] x [fila0..fila1], inclusive, en
/// coordenadas de la grid (fila 0 = ABAJO, como scene::Grid; el layout cuenta
/// cada columna desde arriba, así que la celda 0 es la esquina superior-
/// izquierda).
struct CellRect {
    std::int64_t col0 = 0;
    std::int64_t col1 = -1;
    std::int64_t fila0 = 0;
    std::int64_t fila1 = -1;
};

/// Descompone un intervalo de celdas contiguas (orden COLUMNA-mayor: cada
/// columna llena de arriba a abajo, columnas de izquierda a derecha) en como
/// máximo TRES rectángulos: columna izquierda parcial, bloque central de
/// columnas completas (un solo rectángulo, no uno por columna: una grid de
/// 512 GiB tiene miles de columnas), y columna derecha parcial. Base del
/// relleno con color del monitor RAM: ~500 procesos == ~1500 rectángulos ==
/// 3000 quads, sin el sistema de anclas hash del relleno aleatorio heredado.
[[nodiscard]] std::vector<CellRect> spanRects(const ProcessSpan& span,
                                              const GridDims& dims) noexcept;

/// Triángulos del relleno RAM: vértices INTERCALADOS (x0,y0,r0,g0,b0,...) con
/// 5 floats por vértice, relativos a `origin` (rebasing igual que las líneas);
/// dos triángulos CCW por rectángulo de spanRects, con el color del span
/// (0-255 normalizado a 0-1).
///
/// Regla de visibilidad heredada del proyecto (el relleno NUNCA desaparece al
/// alejar): si un lado del rectángulo mide menos de 1 píxel en pantalla
/// (longitud < `unitsPerPixel`), se extiende hasta `unitsPerPixel` exacto. El
/// desbordamiento resultante sobre vecinos se resuelve por apilado: los spans
/// se emiten del más LIVIANO al más PESADO para que al pintar por encima
/// gane siempre el proceso grande (el orden de spans en el layout es el
/// inverso del de emisión).
[[nodiscard]] std::vector<float> buildRamFillGeometry(const RamLayout& layout,
                                                      const Origin& origin,
                                                      double unitsPerPixel);

/// Índice de celda (orden COLUMNA-mayor: col*rows + posición desde arriba,
/// como usa el layout) de un punto del mundo, o -1 si cae fuera de la grid.
/// `floor` en double: a escala de paginas (<= 2^27) sigue siendo exacto.
/// Debe ser el inverso exacto de spanRects o el hover del título mentiría.
[[nodiscard]] std::int64_t cellIndexAtWorld(const GridDims& dims, double x,
                                            double y) noexcept;

} // namespace scene
