#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "scene/RamLayout.h"

namespace app {

/// Instantánea de RAM lista para el layout: procesos con su PSS en KiB y la
/// RAM total del sistema tambien en KiB (lo que entrega /proc, sin convertir).
struct RamSnapshot {
    std::vector<scene::RamProcess> procs;
    std::uint64_t memTotalKib = 0;
    std::uint64_t seq = 0;  ///< Version monotona: el consumidor solo aplica
                            ///  snapshots con seq mayor que la ultima aplicada.
};

/// Hilo de sondeo de /proc. Escanea cada `interval` (1 s por defecto) y deja
/// el ultimo snapshot disponible para el hilo de render.
///
/// Escaneo completo (un smaps_rollup por proceso) tarda del orden de
/// 100-500 ms: si corriera en el hilo principal la ventana se congelaria cada
/// segundo. Por eso el intercambio es pull: el consumidor (Application)
/// pregunta `takeNewerThan` una vez por frame; nunca hay callbacks hacia GLFW
/// desde el hilo de sondeo (no es thread-safe) y el paso de datos usa mutex.
///
/// `procRoot` es inyectable (igual que en la fase 1) para poder probar el
/// pipeline completo con un arbol falso, sin root.
class RamPoller {
public:
    explicit RamPoller(std::string procRoot = "/proc",
                       std::chrono::milliseconds interval = std::chrono::seconds{1});
    ~RamPoller();

    RamPoller(const RamPoller&) = delete;
    RamPoller& operator=(const RamPoller&) = delete;

    /// Escaneo sincrono (para el primer frame, antes de arrancar la ventana).
    [[nodiscard]] RamSnapshot scanOnce() const;

    /// Lanza el hilo de sondeo periodico. Idempotente: un solo arranque.
    void start();

    /// Copia del ultimo snapshot si es mas nuevo que `lastSeq`; nullopt si no
    /// hay datos frescos desde la ultima consulta.
    [[nodiscard]] std::optional<RamSnapshot> takeNewerThan(std::uint64_t lastSeq) const;

private:
    void loop();

    std::string procRoot_;
    std::chrono::milliseconds interval_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    RamSnapshot latest_{};
    bool stopRequested_ = false;
    std::thread thread_;
    bool started_ = false;
};

} // namespace app
