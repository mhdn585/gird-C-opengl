#pragma once

#include <string>

#include "proc/ProcScanner.h"

namespace ramview::report {

/// Genera el informe de consola (puro: recibe el escaneo y devuelve el texto;
/// main solo lo imprime). El protagonista es el PSS:
///  - tabla ordenada por PSS descendente (empates: pid ascendente),
///  - %MEM sobre MemTotal, barra ASCII proporcional al PSS máximo,
///  - pie con total de PSS y top 5 en texto plano,
///  - procesos sin datos de memoria al final, con PSS como "—".
/// `clockTicksPerSecond` viene de sysconf(_SC_CLK_TCK) para convertir jiffies
/// a segundos de CPU.
[[nodiscard]] std::string renderReport(const proc::ScanResult& scan,
                                       double clockTicksPerSecond);

} // namespace ramview::report
