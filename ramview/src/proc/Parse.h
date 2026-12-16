#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <sys/types.h>

namespace ramview::proc {

/// Funciones PURAS de parseo de los textos de /proc. No tocan el disco: eso
/// permite testear todo el análisis con fixtures embebidos, sin root y sin
/// depender del estado del sistema. Si un campo falta, se deja a 0; si el
/// texto es irreconocible, se devuelve std::nullopt (el llamador decide).

// --- smaps_rollup / smaps -------------------------------------------------

/// Estadísticos de memoria (kB) extraídos de smaps_rollup.
struct MemoryStats {
    std::uint64_t pss = 0;
    std::uint64_t rss = 0;
    std::uint64_t pssAnon = 0;
    std::uint64_t pssFile = 0;
    std::uint64_t pssShmem = 0;
    std::uint64_t privateClean = 0;
    std::uint64_t privateDirty = 0;
    std::uint64_t sharedClean = 0;
    std::uint64_t sharedDirty = 0;
    std::uint64_t swap = 0;
    std::uint64_t swapPss = 0;
};

/// Parsea el contenido completo de smaps_rollup. nullopt si no aparece ni una
/// línea "Pss:" (p. ej. cabecera vacía de un hilo del kernel: el llamador lo
/// trata como ceros reales, no como fallo). La clave debe casar EXACTA:
/// "Pss:" no puede tragarse "Pss_Dirty:".
[[nodiscard]] std::optional<MemoryStats> parseSmapsRollup(std::string_view text);

/// Fallback para kernels sin smaps_rollup: suma las líneas "Pss:" de smaps
/// (una por VMA). nullopt si no hay ninguna.
[[nodiscard]] std::optional<std::uint64_t> sumSmapsPss(std::string_view text);

// --- status ---------------------------------------------------------------

/// Campos que ramview lee de /proc/<pid>/status.
struct StatusInfo {
    pid_t ppid = 0;
    uid_t uid = 0;            // primer Uid de la línea (real)
    char state = '?';         // primera letra de "S (sleeping)"...
    std::uint32_t threads = 0;
    std::uint64_t vmSizeKb = 0;
};

[[nodiscard]] std::optional<StatusInfo> parseStatus(std::string_view text);

// --- stat -----------------------------------------------------------------

/// Campos de /proc/<pid>/stat. El campo comm puede contener ESPACIOS y
/// paréntesis ("(my (app) v2)"): el parseo ancla en el ÚLTIMO ')' de la línea.
struct StatInfo {
    char state = '?';
    pid_t ppid = 0;
    std::uint32_t threads = 0;   // num_threads (campo 20 de la línea)
    std::uint64_t utime = 0;     // campo 14
    std::uint64_t stime = 0;     // campo 15
    std::uint64_t startTime = 0; // campo 22
};

[[nodiscard]] std::optional<StatInfo> parseStat(std::string_view text);

// --- miscelánea -----------------------------------------------------------

/// true si la cadena es no vacía y compuesta solo de dígitos (nombre de
/// directorio PID en /proc). No confía en dirent::d_type (en procfs puede
/// venir DT_UNKNOWN).
[[nodiscard]] bool isAllDigits(std::string_view text);

/// cmdline usa NUL como separador de argumentos; los convertimos en espacios
/// y recortamos el separador final. Vacío => cadena vacía.
[[nodiscard]] std::string normalizeCmdline(std::string_view raw);

/// MemTotal y MemAvailable de /proc/meminfo (kB). Cero por campo ausente.
struct MemInfo {
    std::uint64_t memTotalKb = 0;
    std::uint64_t memAvailableKb = 0;
};

[[nodiscard]] MemInfo parseMemInfo(std::string_view text);

} // namespace ramview::proc
