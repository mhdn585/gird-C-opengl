#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <sys/types.h>

namespace ramview::proc {

/// Instantánea de un proceso leída de /proc. Los valores de memoria están en
/// kB (así lo entrega el kernel). Diseñada sobre el /proc real del sistema
/// (kernel 6.12): smaps_rollup expone Pss, Pss_Anon, Pss_File, Pss_Shmem,
/// Private_Clean/Dirty, Shared_Clean/Dirty, Swap y SwapPss; el resto viene de
/// status, stat, comm y cmdline.
struct ProcessInfo {
    // === Identificación ===
    pid_t pid = 0;
    pid_t ppid = 0;                       // status: PPid
    uid_t uid = 0;                        // status: Uid (real)
    std::string name;                     // comm (sin el salto de línea)
    std::string cmdline;                  // cmdline con los NUL convertidos en espacios
    char state = '?';                     // status: State (R, S, D, Z, T, ...)
    std::uint32_t threads = 0;            // status: Threads

    // === Memoria (smaps_rollup; con fallback a smaps) ===
    // hasMemory=false solo si NINGUNO de los dos archivos pudo abrirse
    // (p. ej. EACCES o carrera con la muerte del proceso). Un hilo del kernel
    // SÍ tiene datos: smaps_rollup legible sin líneas Pss => pss=0 real.
    bool hasMemory = false;
    std::uint64_t pss = 0;                // PSS (métrica principal)
    std::uint64_t rss = 0;                // RSS
    std::uint64_t pssAnon = 0;            // Pss_Anon
    std::uint64_t pssFile = 0;            // Pss_File
    std::uint64_t pssShmem = 0;           // Pss_Shmem
    std::uint64_t privateClean = 0;       // Private_Clean
    std::uint64_t privateDirty = 0;       // Private_Dirty
    std::uint64_t sharedClean = 0;        // Shared_Clean
    std::uint64_t sharedDirty = 0;        // Shared_Dirty
    std::uint64_t swap = 0;               // Swap
    std::uint64_t swapPss = 0;            // SwapPss

    // === Memoria virtual (status) ===
    std::uint64_t vmSize = 0;             // VmSize

    // === Tiempo de CPU (stat) ===
    std::uint64_t utime = 0;              // jiffies de usuario
    std::uint64_t stime = 0;              // jiffies de kernel
    std::uint64_t startTime = 0;          // jiffies desde el arranque

    std::chrono::system_clock::time_point timestamp{};
};

} // namespace ramview::proc
