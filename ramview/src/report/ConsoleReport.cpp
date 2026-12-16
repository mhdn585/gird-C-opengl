#include "report/ConsoleReport.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <ctime>
#include <format>
#include <numeric>
#include <string>
#include <vector>

#include <pwd.h>

namespace ramview::report {
namespace {

constexpr int kNameWidth = 24;

std::string truncate(const std::string& text, int width) {
    if (static_cast<int>(text.size()) <= width) {
        return text;
    }
    return text.substr(0, static_cast<std::size_t>(width));
}

/// kB -> unidad legible base 1024 (el kernel entrega kB; 1024 kB = "1.0 MB").
std::string humanKb(std::uint64_t kb) {
    if (kb < 1024) {
        return std::format("{} kB", kb);
    }
    if (kb < 1024ULL * 1024ULL) {
        return std::format("{:.1f} MB", static_cast<double>(kb) / 1024.0);
    }
    return std::format("{:.2f} GB", static_cast<double>(kb) / (1024.0 * 1024.0));
}

std::string formatTimestamp(std::chrono::system_clock::time_point tp) {
    const std::time_t when = std::chrono::system_clock::to_time_t(tp);
    std::tm tm{};
    if (localtime_r(&when, &tm) == nullptr) {
        return "??";
    }
    char buffer[32];
    if (std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &tm) == 0) {
        return "??";
    }
    return buffer;
}

/// Nombre de usuario para el UID (fallback: el numero, si no hay passwd).
std::string userName(uid_t uid) {
    if (const passwd* pw = getpwuid(uid); pw != nullptr && pw->pw_name != nullptr) {
        return pw->pw_name;
    }
    return std::to_string(uid);
}

std::string pctText(std::uint64_t part, std::uint64_t total) {
    if (total == 0) {
        return "n/d";
    }
    return std::format("{:.1f}", static_cast<double>(part) * 100.0 /
                                     static_cast<double>(total));
}

std::string cpuSeconds(const proc::ProcessInfo& p, double clockTicksPerSecond) {
    if (clockTicksPerSecond <= 0.0) {
        return "n/d";
    }
    return std::format("{:.1f}", static_cast<double>(p.utime + p.stime) /
                                     clockTicksPerSecond);
}

/// Sparkline de un glifo proporcional al PSS maximo. Cero real => sin glifo;
/// no-cero minimo => el glifo mas bajo (nunca se "apaga" un proceso vivo).
std::string bar(std::uint64_t value, std::uint64_t max) {
    static constexpr std::array<const char*, 8> kBlocks = {
        "\xe2\x96\x81", "\xe2\x96\x82", "\xe2\x96\x83", "\xe2\x96\x84",
        "\xe2\x96\x85", "\xe2\x96\x86", "\xe2\x96\x87", "\xe2\x96\x88"};
    if (value == 0 || max == 0) {
        return {};
    }
    const int level = std::clamp(
        static_cast<int>(std::ceil(static_cast<double>(value) * 8.0 /
                                   static_cast<double>(max))),
        1, 8);
    return kBlocks[static_cast<std::size_t>(level - 1)];
}

} // namespace

std::string renderReport(const proc::ScanResult& scan, double clockTicksPerSecond) {
    // Orden: con datos por PSS descendente (empates: pid ascendente); los
    // procesos sin PSS legible, al final, por pid.
    std::vector<const proc::ProcessInfo*> withData;
    std::vector<const proc::ProcessInfo*> withoutData;
    withData.reserve(scan.processes.size());
    for (const auto& p : scan.processes) {
        (p.hasMemory ? withData : withoutData).push_back(&p);
    }
    std::sort(withData.begin(), withData.end(), [](const proc::ProcessInfo* a,
                                                   const proc::ProcessInfo* b) {
        return a->pss != b->pss ? a->pss > b->pss : a->pid < b->pid;
    });

    const std::uint64_t totalPss = std::accumulate(
        withData.begin(), withData.end(), std::uint64_t{0},
        [](std::uint64_t acc, const proc::ProcessInfo* p) { return acc + p->pss; });
    const std::uint64_t maxPss = withData.empty() ? 0 : withData.front()->pss;

    std::string out;
    out += "ramview — consumo de RAM por proceso (métrica: PSS)\n";
    out += std::format("  {}\n", formatTimestamp(scan.timestamp));
    out += std::format("  {} procesos · MemTotal {} · MemAvailable {}\n",
                       scan.processes.size(), humanKb(scan.memory.memTotalKb),
                       humanKb(scan.memory.memAvailableKb));

    if (scan.processes.empty()) {
        out += "  (no se pudo leer ningún proceso)\n";
        return out;
    }

    out += "\n";
    out += std::format("{:>7} {:<14} {:^3}{:>6} {:>11} {:>6} {:>11} {:>11} {:>11} "
                       "{:>11} {:>9} {:>5}  {}\n",
                       "PID", "USUARIO", "ST", "HILOS", "PSS", "%MEM", "ANON", "FILE",
                       "SHMEM", "SWAP", "CPU(s)", "MAPA", "NOMBRE");
    out += std::string(160, '-') + "\n";

    for (const proc::ProcessInfo* p : withData) {
        out += std::format("{:>7} {:<14.14} {:^3}{:>6} {:>11} {:>6} {:>11} {:>11} {:>11} "
                           "{:>11} {:>9} {:>5}  {}\n",
                           p->pid, userName(p->uid), std::string(1, p->state), p->threads,
                           humanKb(p->pss), pctText(p->pss, scan.memory.memTotalKb) + "%",
                           humanKb(p->pssAnon), humanKb(p->pssFile), humanKb(p->pssShmem),
                           humanKb(p->swap), cpuSeconds(*p, clockTicksPerSecond),
                           bar(p->pss, maxPss), truncate(p->name, kNameWidth));
    }
    for (const proc::ProcessInfo* p : withoutData) {
        // Sin PSS legible: la fila existe (el proceso existe) pero las columnas
        // de memoria se marcan con un em-dash, nunca se inventan.
        out += std::format("{:>7} {:<14.14} {:^3}{:>6} {:>11} {:>6} {:>11} {:>11} {:>11} "
                           "{:>11} {:>9} {:>5}  {}\n",
                           p->pid, userName(p->uid), std::string(1, p->state), p->threads,
                           "—", "—", "—", "—", "—", "—",
                           cpuSeconds(*p, clockTicksPerSecond), "",
                           truncate(p->name, kNameWidth));
    }

    out += std::format("\n  Total: {} de PSS con datos ({} % de MemTotal)",
                       humanKb(totalPss), pctText(totalPss, scan.memory.memTotalKb));
    if (!withData.empty()) {
        out += std::format("  ·  mayor: {} (pid {}) {}", withData.front()->name,
                           withData.front()->pid, humanKb(withData.front()->pss));
    }
    out += "\n";
    if (!withoutData.empty()) {
        out += std::format("  Sin datos: {} proceso(s) sin PSS legible\n",
                           withoutData.size());
    }

    out += "  Top 5: ";
    const std::size_t top = std::min<std::size_t>(5, withData.size());
    for (std::size_t i = 0; i < top; ++i) {
        if (i > 0) {
            out += " · ";
        }
        out += std::format("{}. {} {}", i + 1, truncate(withData[i]->name, kNameWidth),
                           humanKb(withData[i]->pss));
    }
    if (top == 0) {
        out += "(sin PSS legible)";
    }
    out += "\n";
    return out;
}

} // namespace ramview::report
