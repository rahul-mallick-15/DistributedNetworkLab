#pragma once

#include "core/types.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace netlab {

// Plain copies of the simulation state, taken once per frame. The UI only ever sees these,
// so drawing needs no locks and cannot disturb the running simulation.

struct NodeSnapshot {
    NodeId id = kGatewayId;
    int row = 0;
    int column = 0;
    bool up = false;
    bool reachable = false;  // the gateway has a route to it
    std::chrono::milliseconds serviceTime{};
    std::size_t queueLength = 0;
    std::size_t queueCapacity = 0;
    int inFlight = 0;  // travelling, queued or being processed
    std::uint64_t completed = 0;
};

struct LinkSnapshot {
    NodeId from = kGatewayId;  // always the smaller id: the upper or left end
    NodeId to = kGatewayId;
    bool cut = false;     // severed by a network partition
    bool usable = false;  // not cut, and both ends are running
    std::uint64_t messagesPerSecond = 0;
};

struct SimulationSnapshot {
    std::vector<NodeSnapshot> nodes;
    std::vector<LinkSnapshot> links;
    RequestCounters counters;
    double throughput = 0.0;  // completed requests per second
    double averageLatencyMs = 0.0;
    double maxLatencyMs = 0.0;
    std::string balancer;  // name of the load-balancing strategy
    int trafficRate = 0;   // requests per second
    bool paused = false;
    bool slowNetwork = false;
    bool partitioned = false;
    std::vector<std::string> events;  // oldest first
};

}  // namespace netlab
