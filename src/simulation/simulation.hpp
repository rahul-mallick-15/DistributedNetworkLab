#pragma once

#include "core/event_log.hpp"
#include "core/metrics.hpp"
#include "core/snapshot.hpp"
#include "core/types.hpp"
#include "network/cluster.hpp"
#include "network/network.hpp"
#include "simulation/load_balancer.hpp"
#include "simulation/traffic_generator.hpp"

#include <cstdint>
#include <map>
#include <random>
#include <utility>

namespace netlab {

// Owns and wires together every part of the simulation, and offers the commands the UI
// needs. The commands and snapshot() are meant to be called from one (UI) thread.
class Simulation {
public:
    Simulation();

    void toggleNode(NodeId id);  // crash the node if it is running, restart it if it is down
    void addNode();
    void crashRandomNode();  // the "chaos monkey"
    void restartAllNodes();
    void trafficSpike();
    void toggleBalancingStrategy();
    void togglePartition();
    void toggleSlowNetwork();
    void togglePause();
    void changeTrafficRate(int delta);

    SimulationSnapshot snapshot();  // not const: it also updates the per-second rates

private:
    void updateRates();

    // Members are constructed top to bottom and destroyed bottom to top. The thread owners
    // come last, so on shutdown the traffic stops first, then the network, then the nodes:
    // nothing is ever used after it has been destroyed.
    EventLog events_;
    Metrics metrics_;
    Cluster cluster_;
    Network network_;
    LoadBalancer balancer_;
    TrafficGenerator traffic_;

    // Rates are measured over one-second windows, which keeps the numbers on screen readable.
    struct RateWindow {
        Clock::time_point start = Clock::now();
        std::uint64_t completed = 0;
        std::uint64_t totalLatencyMicros = 0;
    };
    RateWindow window_;
    double throughput_ = 0.0;
    double averageLatencyMs_ = 0.0;
    double maxLatencyMs_ = 0.0;
    std::map<std::pair<NodeId, NodeId>, std::uint64_t> linkMessagesPerSecond_;

    std::mt19937 random_{std::random_device{}()};
};

}  // namespace netlab
