#include "proc/Parse.h"

#include <charconv>
#include <cstdint>

namespace ramview::proc {
namespace {

/// Entero no firmado al principio del token (hasta el primer no-digito).
[[nodiscard]] std::optional<std::uint64_t> parseUintToken(std::string_view token) {
    std::uint64_t value = 0;
    const auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), value);
    if (ec != std::errc{} || ptr == token.data()) {
        return std::nullopt;
    }
    return value;
}

/// `Clave:` al principio de la linea (coincidencia EXACTA: "Pss:" no puede
/// casar con "Pss_Dirty:" porque despues de la clave exige el dos puntos)
/// seguido de un entero.
[[nodiscard]] std::optional<std::uint64_t> valueAfterKey(std::string_view line,
                                                          std::string_view key) {
    if (!line.starts_with(key)) {
        return std::nullopt;
    }
    line.remove_prefix(key.size());
    if (line.empty() || line.front() != ':') {
        return std::nullopt;
    }
    line.remove_prefix(1);
    while (!line.empty() && (line.front() == ' ' || line.front() == '\t' || line.front() == '\r')) {
        line.remove_prefix(1);
    }
    return parseUintToken(line);
}

/// Recorre lineas de un texto de /proc (acabe o no en '\n'; admite CRLF).
template <typename Fn>
void forEachLine(std::string_view text, Fn&& fn) {
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t nl = text.find('\n', start);
        std::string_view line = text.substr(start, nl == std::string_view::npos
                                                       ? std::string_view::npos
                                                       : nl - start);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        fn(line);
        if (nl == std::string_view::npos) {
            break;
        }
        start = nl + 1;
    }
}

} // namespace

bool isAllDigits(std::string_view text) {
    if (text.empty()) {
        return false;
    }
    for (const char c : text) {
        if (c < '0' || c > '9') {
            return false;
        }
    }
    return true;
}

std::optional<MemoryStats> parseSmapsRollup(std::string_view text) {
    MemoryStats stats;
    bool foundPss = false;
    // OJO al orden no importa: valueAfterKey exige ':' tras la clave, asi que
    // "Swap:" jamas casa con "SwapPss:" ni "Pss:" con "Pss_Dirty:".
    forEachLine(text, [&](std::string_view line) {
        if (auto v = valueAfterKey(line, "Pss")) {
            stats.pss = *v;
            foundPss = true;
        } else if (auto v = valueAfterKey(line, "Rss")) {
            stats.rss = *v;
        } else if (auto v = valueAfterKey(line, "Pss_Anon")) {
            stats.pssAnon = *v;
        } else if (auto v = valueAfterKey(line, "Pss_File")) {
            stats.pssFile = *v;
        } else if (auto v = valueAfterKey(line, "Pss_Shmem")) {
            stats.pssShmem = *v;
        } else if (auto v = valueAfterKey(line, "Private_Clean")) {
            stats.privateClean = *v;
        } else if (auto v = valueAfterKey(line, "Private_Dirty")) {
            stats.privateDirty = *v;
        } else if (auto v = valueAfterKey(line, "Shared_Clean")) {
            stats.sharedClean = *v;
        } else if (auto v = valueAfterKey(line, "Shared_Dirty")) {
            stats.sharedDirty = *v;
        } else if (auto v = valueAfterKey(line, "Swap")) {
            stats.swap = *v;
        } else if (auto v = valueAfterKey(line, "SwapPss")) {
            stats.swapPss = *v;
        }
    });
    if (!foundPss) {
        return std::nullopt; // rollup sin campos = hilo del kernel (0 real)
    }
    return stats;
}

std::optional<std::uint64_t> sumSmapsPss(std::string_view text) {
    std::uint64_t total = 0;
    bool any = false;
    forEachLine(text, [&](std::string_view line) {
        if (auto v = valueAfterKey(line, "Pss")) {
            total += *v;
            any = true;
        }
    });
    if (!any) {
        return std::nullopt;
    }
    return total;
}

std::optional<StatusInfo> parseStatus(std::string_view text) {
    StatusInfo info;
    bool found = false;
    forEachLine(text, [&](std::string_view line) {
        if (auto v = valueAfterKey(line, "PPid")) {
            info.ppid = static_cast<pid_t>(*v);
            found = true;
        } else if (auto v = valueAfterKey(line, "Uid")) {
            info.uid = static_cast<uid_t>(*v); // primer numero: Uid real
            found = true;
        } else if (auto v = valueAfterKey(line, "Threads")) {
            info.threads = static_cast<std::uint32_t>(*v);
            found = true;
        } else if (auto v = valueAfterKey(line, "VmSize")) {
            info.vmSizeKb = *v;
            found = true;
        } else if (line.starts_with("State:")) {
            std::string_view rest = line.substr(6);
            while (!rest.empty() && (rest.front() == ' ' || rest.front() == '\t')) {
                rest.remove_prefix(1);
            }
            if (!rest.empty()) {
                info.state = rest.front(); // "S (sleeping)" => 'S'
                found = true;
            }
        }
    });
    if (!found) {
        return std::nullopt;
    }
    return info;
}

std::optional<StatInfo> parseStat(std::string_view text) {
    // El campo comm puede contener espacios y ')': todo offset se ancla en el
    // ULTIMO ')' de la linea.
    const std::size_t close = text.rfind(')');
    if (close == std::string_view::npos) {
        return std::nullopt;
    }
    std::string_view rest = text.substr(close + 1);
    while (!rest.empty() && rest.front() == ' ') {
        rest.remove_prefix(1);
    }
    // Tokens tras comm (numeracion original de stat, -2):
    //   [0]=state(3) [1]=ppid(4) [11]=utime(14) [12]=stime(15)
    //   [17]=num_threads(20) [19]=starttime(22)
    constexpr std::size_t kTokenosHastaStarttime = 20;
    std::optional<StatInfo> info;
    for (std::size_t index = 0; index < kTokenosHastaStarttime; ++index) {
        const std::size_t space = rest.find(' ');
        const std::string_view token =
            space == std::string_view::npos ? rest : rest.substr(0, space);
        if (token.empty()) {
            return std::nullopt; // linea truncada
        }
        switch (index) {
        case 0:
            info.emplace();
            info->state = token.front();
            break;
        case 1: {
            auto v = parseUintToken(token);
            if (!v) {
                return std::nullopt;
            }
            info->ppid = static_cast<pid_t>(*v);
            break;
        }
        case 11:
        case 12:
        case 17:
        case 19: {
            auto v = parseUintToken(token);
            if (!v) {
                return std::nullopt;
            }
            if (index == 11) {
                info->utime = *v;
            } else if (index == 12) {
                info->stime = *v;
            } else if (index == 17) {
                info->threads = static_cast<std::uint32_t>(*v);
            } else {
                info->startTime = *v;
            }
            break;
        }
        default:
            break; // campos que ramview no usa
        }
        if (space == std::string_view::npos) {
            // La linea terminaba justo en este token: solo es valido si ya
            // tenemos hasta starttime.
            return index + 1 == kTokenosHastaStarttime ? info : std::nullopt;
        }
        rest = rest.substr(space + 1);
        while (!rest.empty() && rest.front() == ' ') {
            rest.remove_prefix(1);
        }
    }
    return info;
}

std::string normalizeCmdline(std::string_view raw) {
    std::string out;
    std::size_t start = 0;
    while (start <= raw.size()) {
        const std::size_t sep = raw.find('\0', start);
        const std::size_t len =
            sep == std::string_view::npos ? std::string_view::npos : sep - start;
        const std::string_view arg = raw.substr(start, len);
        if (!arg.empty()) {
            if (!out.empty()) {
                out += ' ';
            }
            out += arg;
        }
        if (sep == std::string_view::npos) {
            break;
        }
        start = sep + 1;
    }
    return out;
}

MemInfo parseMemInfo(std::string_view text) {
    MemInfo info;
    forEachLine(text, [&](std::string_view line) {
        if (auto v = valueAfterKey(line, "MemTotal")) {
            info.memTotalKb = *v;
        } else if (auto v = valueAfterKey(line, "MemAvailable")) {
            info.memAvailableKb = *v;
        }
    });
    return info;
}

} // namespace ramview::proc
