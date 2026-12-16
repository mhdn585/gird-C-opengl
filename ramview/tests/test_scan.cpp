// Tests del escaner sobre un arbol /proc FALSO en /tmp: cubre la E/S real
// (readdir, apertura de ficheros, carreras de procesos) sin necesidad de root.

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <ranges>
#include <set>
#include <source_location>
#include <string>
#include <vector>

#include <unistd.h>

#include "proc/ProcScanner.h"

namespace {

int failures = 0;
std::set<int> assertSites;

void check(bool condition, const char* what,
           std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    if (!condition) {
        ++failures;
        std::printf("FALLO: %s\n", what);
    }
}

void writeFile(const std::filesystem::path& path, std::string_view content) {
    std::ofstream out(path, std::ios::binary);
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    if (!out) {
        std::printf("FALLO: no se pudo escribir %s\n", path.string().c_str());
        ++failures;
    }
}

const ramview::proc::ProcessInfo* find(const std::vector<ramview::proc::ProcessInfo>& v,
                                       pid_t pid) {
    for (const auto& p : v) {
        if (p.pid == pid) {
            return &p;
        }
    }
    return nullptr;
}

} // namespace

int main() {
    namespace fs = std::filesystem;
    using namespace ramview::proc;

    const fs::path root = fs::temp_directory_path() /
                          std::format("ramview_fixture_{}", static_cast<long>(::getpid()));
    std::error_code ec;
    fs::remove_all(root, ec);

    // --- pid 100: proceso normal con smaps_rollup completo -------------------
    const fs::path p100 = root / "100";
    fs::create_directories(p100);
    writeFile(p100 / "status", "Name:	app\nState:	S (sleeping)\nPPid:	1\n"
                               "Uid:	1000	1000	1000	1000\n"
                               "VmSize:	   66920 kB\nThreads:	3\n");
    writeFile(p100 / "comm", "app\n");
    writeFile(p100 / "cmdline", std::string("/usr/bin/app") + '\0' + "--flag" + '\0');
    writeFile(p100 / "stat",
              "100 (app) S 1 100 100 0 -1 4194304 1 2 0 0 100 50 0 0 20 0 3 0 4000 66920 1");
    writeFile(p100 / "smaps_rollup",
              "00400000-7ffd0000 ---p 00000000 00:00 0  [rollup]\n"
              "Rss:  900 kB\nPss:  500000 kB\nPss_Anon:  400000 kB\nPss_File:  90000 kB\n"
              "Pss_Shmem:  1000 kB\nPrivate_Clean:  2 kB\nPrivate_Dirty:  499998 kB\n"
              "Shared_Clean:  400 kB\nShared_Dirty:  0 kB\nSwap:  7 kB\nSwapPss:  3 kB\n");

    // --- pid 200: hilo del kernel (rollup sin lineas Pss => 0 real) ----------
    const fs::path p200 = root / "200";
    fs::create_directories(p200);
    writeFile(p200 / "status", "Name:	kworker/0:1\nState:	S (sleeping)\nPPid:	2\n"
                               "Uid:	0	0	0	0\nVmSize:	       0 kB\nThreads:	1\n");
    writeFile(p200 / "comm", "kworker/0:1\n");
    writeFile(p200 / "cmdline", "");
    writeFile(p200 / "stat", "200 (kworker/0:1) S 2 200 200 0 -1 2097216 0 0 0 0 0 0 0 0 20 0 1 0 3");
    writeFile(p200 / "smaps_rollup",
              "0000000000000000-0000000000000000 ---p 00000000 00:00 0  [rollup]\n");

    // --- pid 300: sin smaps_rollup NI smaps (p. ej. protegido) => sin datos --
    const fs::path p300 = root / "300";
    fs::create_directories(p300);
    writeFile(p300 / "status", "Name:	fantasma\nState:	R (running)\nPPid:	9\n"
                               "Uid:	0	0	0	0\nVmSize:	1 kB\nThreads:	1\n");
    writeFile(p300 / "comm", "fantasma\n");

    // --- pid 400: sin rollup pero CON smaps => fallback suma 12+111 = 123 ----
    const fs::path p400 = root / "400";
    fs::create_directories(p400);
    writeFile(p400 / "status", "Name:	viejo\nState:	S (sleeping)\nPPid:	1\n"
                               "Uid:	1000	1000	1000	1000\nVmSize:	2 kB\nThreads:	1\n");
    writeFile(p400 / "comm", "viejo\n");
    writeFile(p400 / "smaps",
              "7f00-7f01 rw-p 00000000 00:00 0\nPss:  12 kB\nPss_Dirty:  9 kB\n"
              "7f01-7f02 rw-p 00000000 00:00 0\nPss:  111 kB\n");

    // --- pid 500: muerto entre el readdir y la lectura (sin status) ---------
    fs::create_directories(root / "500");

    // --- ruido: entradas no numericas que deben ignorarse -------------------
    fs::create_directories(root / "self");
    fs::create_directories(root / "sys");
    writeFile(root / "version", "Linux version 6.12.118\n");
    writeFile(root / "meminfo", "MemTotal:       8388608 kB\nMemAvailable:   4194304 kB\n");

    const ScanResult scan = scanProcesses(root.string());

    check(scan.processes.size() == 4, "4 procesos: se ignoran no-PIDs y el muerto sin status");
    check(scan.vanished == 1, "pid 500 (sin status) contabilizado como desaparecido");
    check(scan.withoutMemoryData == 1, "pid 300 contabilizado como sin datos de memoria");
    check(scan.memory.memTotalKb == 8388608 && scan.memory.memAvailableKb == 4194304,
          "meminfo del sistema leido");
    check(scan.timestamp.time_since_epoch().count() > 0, "timestamp de captura fijado");
    check(scan.processes.size() >= 2 &&
              std::ranges::is_sorted(scan.processes, {}, &ProcessInfo::pid),
          "procesos ordenados por pid (determinismo del scan)");

    if (const auto* a = find(scan.processes, 100)) {
        check(a->pss == 500000 && a->hasMemory, "100: PSS principal");
        check(a->pssAnon == 400000 && a->pssFile == 90000 && a->pssShmem == 1000, "100: Pss_*");
        check(a->privateDirty == 499998 && a->sharedClean == 400, "100: private/shared");
        check(a->swap == 7 && a->swapPss == 3, "100: swap");
        check(a->name == "app", "100: comm sin salto de linea");
        check(a->cmdline == "/usr/bin/app --flag", "100: cmdline normalizado");
        check(a->state == 'S' && a->ppid == 1 && a->uid == 1000 && a->threads == 3,
              "100: identidad desde status");
        check(a->vmSize == 66920, "100: VmSize");
        check(a->utime == 100 && a->stime == 50 && a->startTime == 4000, "100: CPU desde stat");
    } else {
        check(false, "existe el pid 100");
    }

    if (const auto* k = find(scan.processes, 200)) {
        check(k->hasMemory && k->pss == 0, "200: kthread con rollup vacio => PSS 0 real");
        check(k->uid == 0 && k->name == "kworker/0:1", "200: identidad de kthread");
        check(k->cmdline.empty(), "200: kthread sin cmdline");
    } else {
        check(false, "existe el pid 200");
    }

    if (const auto* f = find(scan.processes, 300)) {
        check(!f->hasMemory && f->pss == 0, "300: sin smaps => hasMemory=false");
        check(f->state == 'R', "300: identidad leida igualmente");
    } else {
        check(false, "existe el pid 300");
    }

    if (const auto* o = find(scan.processes, 400)) {
        check(o->hasMemory && o->pss == 123, "400: fallback smaps suma el Pss de cada VMA");
    } else {
        check(false, "existe el pid 400");
    }

    fs::remove_all(root, ec);
    if (failures != 0) {
        std::printf("test_scan: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_scan: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
