#include "app/SignalHandler.h"

#include <atomic>
#include <csignal>

namespace {

std::atomic<bool> g_sigintReceived{false};

void onSigint(int) {
    g_sigintReceived.store(true, std::memory_order_relaxed);
}

} // namespace

namespace app {

void SignalHandler::install() {
    struct sigaction action {};
    action.sa_handler = onSigint;
    sigemptyset(&action.sa_mask);
    // Sin SA_RESTART: así un SIGINT rompe el getline bloqueante del menú.
    action.sa_flags = 0;
    sigaction(SIGINT, &action, nullptr);
}

void SignalHandler::reset() noexcept {
    g_sigintReceived.store(false, std::memory_order_relaxed);
}

bool SignalHandler::interrupted() noexcept {
    return g_sigintReceived.load(std::memory_order_relaxed);
}

} // namespace app
