#pragma once

#include <chrono>
#include <string>
#include <vector>

#include "proc/Parse.h"
#include "proc/ProcessInfo.h"

namespace ramview::proc {

/// Resultado de una pasada completa sobre /proc.
struct ScanResult {
    std::vector<ProcessInfo> processes;
    MemInfo memory;                              // de <procRoot>/meminfo
    std::size_t withoutMemoryData = 0;           // procesos sin PSS legible
    std::size_t vanished = 0;                    // PIDs muertos durante el scan
    std::chrono::system_clock::time_point timestamp{};
};

/// Lee `procRoot` (por defecto "/proc", inyectable para poder testear el
/// escáner completo con un árbol falso, sin root). Un proceso que muere entre
/// el readdir y la lectura simplemente no aparece: es una carrera normal de
/// /proc, no un error.
///
/// Requisito real de uso: smaps_rollup de procesos AJENOS solo es legible con
/// CAP_SYS_PTRACE (típicamente root); sin él, esos procesos salen con
/// hasMemory=false y su PSS se marca como sin datos.
[[nodiscard]] ScanResult scanProcesses(const std::string& procRoot = "/proc");

} // namespace ramview::proc
