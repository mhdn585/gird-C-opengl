#include "proc/ProcScanner.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <string_view>
#include <utility>

#include <dirent.h>

namespace ramview::proc {
namespace {

/// Lee un fichero de /proc entero en memoria. OJO: los ficheros de /proc
/// declaran tamano 0 en stat() pero se leen hasta EOF sin problema, y pueden
/// contener NUL (cmdline) por eso se leen en binario como buffer.
/// true => abierto y leido (aunque el contenido este vacio); false => no se
/// pudo abrir (no existe, EACCES, o el proceso murio).
bool readFileToString(const std::string& path, std::string& out) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    return !file.bad();
}

/// Vuelca los stats del rollup en la ficha del proceso.
void applyMemory(ProcessInfo& proc, const MemoryStats& stats) {
    proc.hasMemory = true;
    proc.pss = stats.pss;
    proc.rss = stats.rss;
    proc.pssAnon = stats.pssAnon;
    proc.pssFile = stats.pssFile;
    proc.pssShmem = stats.pssShmem;
    proc.privateClean = stats.privateClean;
    proc.privateDirty = stats.privateDirty;
    proc.sharedClean = stats.sharedClean;
    proc.sharedDirty = stats.sharedDirty;
    proc.swap = stats.swap;
    proc.swapPss = stats.swapPss;
}

std::vector<pid_t> listPids(const std::string& procRoot) {
    std::vector<pid_t> pids;
    DIR* dir = opendir(procRoot.c_str());
    if (!dir) {
        return pids;
    }
    while (const dirent* entry = readdir(dir)) {
        // En procfs d_type puede venir DT_UNKNOWN: la unica señal fiable es el
        // nombre compuesto solo por digitos.
        const std::string_view name = entry->d_name;
        if (!isAllDigits(name)) {
            continue;
        }
        long long value = 0;
        const auto [ptr, ec] =
            std::from_chars(name.data(), name.data() + name.size(), value);
        if (ec == std::errc{} && ptr == name.data() + name.size() && value > 0) {
            pids.push_back(static_cast<pid_t>(value));
        }
    }
    closedir(dir);
    std::sort(pids.begin(), pids.end()); // determinismo del scan
    return pids;
}

} // namespace

ScanResult scanProcesses(const std::string& procRoot) {
    ScanResult result;
    result.timestamp = std::chrono::system_clock::now();

    std::string text;
    if (readFileToString(procRoot + "/meminfo", text)) {
        result.memory = parseMemInfo(text);
    }

    for (const pid_t pid : listPids(procRoot)) {
        const std::string base = procRoot + "/" + std::to_string(pid);

        // status es el ancla: sin el no hay ficha (muerto o ilegible).
        std::string statusText;
        if (!readFileToString(base + "/status", statusText)) {
            ++result.vanished;
            continue;
        }
        const auto status = parseStatus(statusText);
        if (!status) {
            ++result.vanished;
            continue;
        }

        ProcessInfo proc;
        proc.pid = pid;
        proc.ppid = status->ppid;
        proc.uid = status->uid;
        proc.state = status->state;
        proc.threads = status->threads;
        proc.vmSize = status->vmSizeKb;
        proc.timestamp = result.timestamp;

        if (readFileToString(base + "/comm", text)) {
            while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
                text.pop_back();
            }
            proc.name = text;
        }

        if (readFileToString(base + "/cmdline", text)) {
            proc.cmdline = normalizeCmdline(text);
        }

        // CPU solo vive en stat (status no lo expone).
        if (readFileToString(base + "/stat", text)) {
            if (const auto stat = parseStat(text)) {
                proc.utime = stat->utime;
                proc.stime = stat->stime;
                proc.startTime = stat->startTime;
            }
        }

        // Memoria: smaps_rollup (kernel 4.14+) con degradacion a smaps. Un
        // rollup legible pero sin lineas Pss (hilo del kernel) es un cero REAL,
        // no un fallo: hasMemory queda true con pss = 0.
        if (readFileToString(base + "/smaps_rollup", text)) {
            if (const auto stats = parseSmapsRollup(text)) {
                applyMemory(proc, *stats);
            } else {
                proc.hasMemory = true; // kthread: ceros por defecto
            }
        } else if (readFileToString(base + "/smaps", text)) {
            if (const auto total = sumSmapsPss(text)) {
                proc.hasMemory = true;
                proc.pss = *total; // fallback: no hay desglose pss_* en el camino lento
            }
        }
        if (!proc.hasMemory) {
            ++result.withoutMemoryData;
        }

        result.processes.push_back(std::move(proc));
    }
    return result;
}

} // namespace ramview::proc
