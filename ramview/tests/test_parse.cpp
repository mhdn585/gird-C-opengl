// Tests del parseo puro de /proc. Fixtures capturados de un kernel 6.12 real
// (Debian 13). No tocan el disco ni requieren root.

#include <cstdio>
#include <set>
#include <source_location>
#include <string>
#include <string_view>

#include "proc/Parse.h"

namespace {

int failures = 0;

/// Aserciones EJECUTADAS, deduplicadas por linea de codigo (patron del repo).
std::set<int> assertSites;

void check(bool condition, const char* what,
           std::source_location loc = std::source_location::current()) {
    assertSites.insert(loc.line());
    if (!condition) {
        ++failures;
        std::printf("FALLO: %s\n", what);
    }
}

} // namespace

int main() {
    using namespace ramview::proc;

    // --- smaps_rollup: captura real (procesos con shmem) -------------------
    const std::string_view rollup = R"PROC(55f2eeee3000-7fff193c0000 ---p 00000000 00:00 0                          [rollup]
Rss:                1996 kB
Pss:                 175 kB
Pss_Dirty:           108 kB
Pss_Anon:            108 kB
Pss_File:             67 kB
Pss_Shmem:             0 kB
Shared_Clean:       1844 kB
Shared_Dirty:          0 kB
Private_Clean:        44 kB
Private_Dirty:       108 kB
Referenced:         1996 kB
Anonymous:           108 kB
KSM:                   0 kB
LazyFree:              0 kB
AnonHugePages:         0 kB
ShmemPmdMapped:        0 kB
FilePmdMapped:         0 kB
Shared_Hugetlb:        0 kB
Private_Hugetlb:       0 kB
Swap:                  0 kB
SwapPss:               0 kB
Locked:                0 kB
)PROC";

    const auto stats = parseSmapsRollup(rollup);
    check(stats.has_value(), "smaps_rollup real parseado");
    if (stats) {
        check(stats->pss == 175, "Pss exacto (no se traga Pss_Dirty/Pss_Anon)");
        check(stats->rss == 1996, "Rss");
        check(stats->pssAnon == 108, "Pss_Anon");
        check(stats->pssFile == 67, "Pss_File");
        check(stats->pssShmem == 0, "Pss_Shmem");
        check(stats->privateClean == 44 && stats->privateDirty == 108, "Private_Clean/Dirty");
        check(stats->sharedClean == 1844 && stats->sharedDirty == 0, "Shared_Clean/Dirty");
        check(stats->swap == 0 && stats->swapPss == 0, "Swap/SwapPss");
    }

    // Un Pss con valores bien distintos para cazar confusiones de clave.
    const std::string_view rollupRuido =
        "Pss: 1 kB\nPss_Dirty: 2 kB\nPss_Anon: 4 kB\nPss_File: 8 kB\nPss_Shmem: 16 kB\n";
    const auto ruido = parseSmapsRollup(rollupRuido);
    check(ruido && ruido->pss == 1 && ruido->pssAnon == 4 && ruido->pssFile == 8 &&
              ruido->pssShmem == 16,
          "claves Pss_* no se pisan entre si");

    // Rollup de hilo del kernel: solo la linea de cabecera, sin campos.
    const std::string_view rollupKthread =
        "0000000000000000-0000000000000000 ---p 00000000 00:00 0                          [rollup]\n";
    check(!parseSmapsRollup(rollupKthread).has_value(), "rollup de kthread sin Pss => nullopt");
    check(!parseSmapsRollup("").has_value(), "rollup vacio => nullopt");

    // --- fallback smaps (suma de Pss por VMA) -------------------------------
    const std::string_view smaps = R"PROC(7f0000000000-7f0000010000 r-xp 00000000 08:01 1234 /lib/x.so
Size:                 64 kB
Rss:                  40 kB
Pss:                  12 kB
Pss_Dirty:             4 kB
7f0000010000-7f0000020000 rw-p 00000000 00:00 0 [heap]
Rss:                  90 kB
Pss:                  90 kB
Anonymous:            90 kB
)PROC";
    const auto suma = sumSmapsPss(smaps);
    check(suma.has_value() && *suma == 102, "smaps: suma Pss por VMA (12+90), ignora Pss_Dirty");
    check(!sumSmapsPss("Rss: 5 kB\n").has_value(), "smaps sin Pss => nullopt");

    // --- status -------------------------------------------------------------
    const std::string_view status = R"PROC(Name:	my app
Umask:	0022
State:	S (sleeping)
Tgid:	4242
Pid:	4242
PPid:	1
TracerPid:	0
Uid:	1000	1000	1000	1000
Gid:	1000	1000	1000	1000
VmSize:	   66920 kB
VmRSS:	    2376 kB
Threads:	7
)PROC";
    const auto st = parseStatus(status);
    check(st.has_value(), "status parseado");
    if (st) {
        check(st->ppid == 1, "PPid");
        check(st->uid == 1000, "Uid: solo el primero (real)");
        check(st->state == 'S', "State: solo la letra");
        check(st->threads == 7, "Threads");
        check(st->vmSizeKb == 66920, "VmSize en kB (espacios de relleno incluidos)");
    }
    check(!parseStatus("Pais: Espana\n").has_value(), "status sin ninguna clave => nullopt");

    // --- stat: el campo comm puede llevar espacios Y parentesis -------------
    const std::string_view statNormal =
        "6568 (cat) R 6562 6562 2348 0 -1 4194304 94 0 0 0 121 42 0 0 20 0 3 0 665016 "
        "5980160 472";
    const auto sn = parseStat(statNormal);
    check(sn.has_value(), "stat normal parseado");
    if (sn) {
        check(sn->state == 'R' && sn->ppid == 6562, "stat: estado y PPid");
        check(sn->utime == 121 && sn->stime == 42, "stat: utime(14) y stime(15)");
        check(sn->threads == 3, "stat: num_threads(20)");
        check(sn->startTime == 665016, "stat: starttime(22)");
    }

    const std::string_view statTrampa =
        "77 (weird (name) v2) S 76 77 70 0 -1 4194304 1 2 0 0 5 6 0 0 20 0 2 0 12345 67890 1";
    const auto st2 = parseStat(statTrampa);
    check(st2.has_value(), "stat con comm '(weird (name) v2)' parseado");
    if (st2) {
        check(st2->state == 'S' && st2->ppid == 76, "stat trampa: ancla en el ultimo ')'");
        check(st2->utime == 5 && st2->stime == 6, "stat trampa: utime/stime");
        check(st2->threads == 2 && st2->startTime == 12345, "stat trampa: threads/starttime");
    }

    check(!parseStat("sin parentesis R 1 1\n").has_value(), "stat sin comm => nullopt");
    check(!parseStat("5 (x) R 1 1\n").has_value(), "stat truncado (faltan campos) => nullopt");

    // --- cmdline ------------------------------------------------------------
    std::string raw;
    raw += "/usr/bin/x";
    raw += '\0';
    raw += "--flag";
    raw += '\0';
    raw += "otro";
    raw += '\0';
    raw += '\0';
    check(normalizeCmdline(raw) == "/usr/bin/x --flag otro", "cmdline: NUL->espacios sin cola");
    check(normalizeCmdline("").empty(), "cmdline de kthread => vacio");

    // --- meminfo ------------------------------------------------------------
    const std::string_view meminfo =
        "MemTotal:       5983260 kB\nMemFree:         123456 kB\n"
        "MemAvailable:   3775552 kB\nBuffers:          12345 kB\n";
    const auto mi = parseMemInfo(meminfo);
    check(mi.memTotalKb == 5983260, "MemTotal");
    check(mi.memAvailableKb == 3775552, "MemAvailable");
    check(parseMemInfo("Buffers: 1 kB\n").memTotalKb == 0, "MemTotal ausente => 0");

    // --- isAllDigits ----------------------------------------------------------
    check(isAllDigits("1234"), "isAllDigits: pid valido");
    check(!isAllDigits(""), "isAllDigits: vacio no vale");
    check(!isAllDigits("1a2"), "isAllDigits: con letra no vale");
    check(!isAllDigits("-3"), "isAllDigits: con signo no vale");
    check(!isAllDigits("self"), "isAllDigits: enlaces tipo self no valen");

    if (failures != 0) {
        std::printf("test_parse: %d fallo(s) (tras %d asserts)\n", failures,
                    static_cast<int>(assertSites.size()));
        return 1;
    }
    std::printf("test_parse: OK (%d asserts)\n", static_cast<int>(assertSites.size()));
    return 0;
}
