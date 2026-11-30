// Distributed Network Lab: an interactive, terminal-based simulation of a small cluster.
// The main thread is the UI: it reads keys, applies commands and draws ten frames a second.
// See README.md for the controls and a tour of the code.

#include "core/config.hpp"
#include "simulation/simulation.hpp"
#include "ui/dashboard.hpp"
#include "ui/terminal.hpp"

#include <atomic>
#include <cctype>
#include <chrono>
#include <csignal>
#include <memory>
#include <optional>
#include <thread>

namespace {

constexpr std::chrono::milliseconds kFrameInterval{100};

std::atomic<bool> interrupted{false};  // set by Ctrl+C, so the terminal is still restored

enum class Action { Continue, Reset, Quit };

Action handleKey(char key, netlab::Simulation& simulation) {
    if (key >= '1' && key <= '9') {
        simulation.toggleNode(key - '0');
        return Action::Continue;
    }
    switch (std::tolower(static_cast<unsigned char>(key))) {
        case 'a': simulation.addNode(); break;
        case 'k': simulation.crashRandomNode(); break;
        case 'r': simulation.restartAllNodes(); break;
        case 't': simulation.trafficSpike(); break;
        case 'l': simulation.toggleBalancingStrategy(); break;
        case 'n': simulation.togglePartition(); break;
        case 'd': simulation.toggleSlowNetwork(); break;
        case 'p': simulation.togglePause(); break;
        case '+':
        case '=': simulation.changeTrafficRate(+netlab::config::kTrafficRateStep); break;
        case '-':
        case '_': simulation.changeTrafficRate(-netlab::config::kTrafficRateStep); break;
        case 'x': return Action::Reset;
        case 'q': return Action::Quit;
        default: break;
    }
    return Action::Continue;
}

}  // namespace

int main() {
    std::signal(SIGINT, [](int) { interrupted = true; });

    netlab::Terminal terminal;
    auto simulation = std::make_unique<netlab::Simulation>();

    while (!interrupted) {
        while (const std::optional<char> key = terminal.pollKey()) {
            switch (handleKey(*key, *simulation)) {
                case Action::Quit: return 0;
                case Action::Reset:
                    simulation.reset();  // stop every thread of the old simulation first
                    simulation = std::make_unique<netlab::Simulation>();
                    break;
                case Action::Continue: break;
            }
        }
        terminal.draw(netlab::renderDashboard(simulation->snapshot()));
        std::this_thread::sleep_for(kFrameInterval);
    }
    return 0;
}
