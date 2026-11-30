#pragma once

#include <array>
#include <chrono>
#include <cstddef>

// Every tunable number of the simulation, in one place.
namespace netlab::config {

// Nodes fill a grid row by row. Nine slots means keys 1-9 can address every node.
inline constexpr int kGridColumns = 3;
inline constexpr int kMaxNodes = 9;
inline constexpr int kInitialNodes = 6;

// Time each node needs per request. The nodes deliberately differ in speed: round-robin
// then overloads the slow ones, while least-connections adapts. That makes the two
// load-balancing strategies visibly different.
inline constexpr std::array<int, kMaxNodes> kServiceTimeMs = {4, 6, 10, 5, 8, 4, 7, 5, 9};

constexpr std::chrono::milliseconds serviceTimeOf(int nodeId) {
    return std::chrono::milliseconds{kServiceTimeMs[static_cast<std::size_t>(nodeId - 1)]};
}

// Requests a node can buffer. When its queue is full, new requests are dropped.
inline constexpr std::size_t kQueueCapacity = 250;

// Client traffic, in requests per second.
inline constexpr int kDefaultTrafficRate = 800;
inline constexpr int kTrafficRateStep = 100;
inline constexpr int kMaxTrafficRate = 3000;
inline constexpr int kSpikeSize = 1000;  // extra requests sent at once by a traffic spike

// Every network hop costs kHopLatency plus up to kHopJitter of random delay.
inline constexpr std::chrono::microseconds kHopLatency{2000};
inline constexpr std::chrono::microseconds kHopJitter{1000};
inline constexpr std::chrono::milliseconds kSlowNetworkHopLatency{25};  // added per hop when slow

// How often the load balancer re-checks which nodes are alive and reachable.
inline constexpr std::chrono::milliseconds kHealthCheckInterval{500};

// How many recent events the dashboard shows.
inline constexpr std::size_t kEventLogSize = 3;

}  // namespace netlab::config
