#include "app/RamPoller.h"

#include <utility>

#include "proc/ProcScanner.h"

namespace app {

namespace {

/// Convierte el resultado del escáner de fase 1 al vocabulario del layout.
/// Los procesos sin datos de memoria (p. ej. protegidos pese a root) quedan
/// con pss=0 y el layout los descarta: una pagina que no existe no pinta.
scene::RamProcess toRamProcess(const ramview::proc::ProcessInfo& p) {
    scene::RamProcess rp;
    rp.pid = static_cast<std::int64_t>(p.pid);
    rp.name = p.name;
    rp.pssKib = p.pss;  // KiB crudos del kernel: ni una conversion de mas.
    return rp;
}

} // namespace

RamPoller::RamPoller(std::string procRoot, std::chrono::milliseconds interval)
    : procRoot_(std::move(procRoot)), interval_(interval) {}

RamPoller::~RamPoller() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopRequested_ = true;
    }
    cv_.notify_all();
    if (thread_.joinable()) {
        thread_.join();
    }
}

RamSnapshot RamPoller::scanOnce() const {
    const ramview::proc::ScanResult scan = ramview::proc::scanProcesses(procRoot_);
    RamSnapshot snap;
    snap.procs.reserve(scan.processes.size());
    for (const auto& p : scan.processes) {
        snap.procs.push_back(toRamProcess(p));
    }
    snap.memTotalKib = scan.memory.memTotalKb;
    return snap;
}

void RamPoller::start() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (started_) {
            return;
        }
        started_ = true;
    }
    thread_ = std::thread(&RamPoller::loop, this);
}

std::optional<RamSnapshot> RamPoller::takeNewerThan(std::uint64_t lastSeq) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (latest_.seq > lastSeq) {
        return latest_;  // copia: ~500 entradas, una vez por segundo.
    }
    return std::nullopt;
}

void RamPoller::loop() {
    while (true) {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait_for(lock, interval_, [this] { return stopRequested_; });
            if (stopRequested_) {
                return;
            }
        }
        // El escaneo corre SIN la mutex: pan/zoom siguen fluidos mientras se
        // lee /proc; solo el intercambio final la necesita.
        RamSnapshot snap = scanOnce();
        std::lock_guard<std::mutex> lock(mutex_);
        if (stopRequested_) {
            return;
        }
        snap.seq = latest_.seq + 1;
        latest_ = std::move(snap);
    }
}

} // namespace app
