#pragma once

#include "core/event_log.hpp"
#include "core/metrics.hpp"
#include "core/types.hpp"
#include "network/cluster.hpp"

#include <atomic>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace netlab {

enum class BalancingStrategy {
    RoundRobin,        // take turns, no matter how busy each node is
    LeastConnections,  // pick the node with the fewest requests in flight
};

std::string_view nameOf(BalancingStrategy strategy);

// Chooses the node that serves each request.
//
// Only nodes that passed the latest health check are candidates. Health checks run every
// config::kHealthCheckInterval, so a node that has just crashed keeps receiving requests
// for a moment: the failure-detection delay that every real load balancer has.
//
// pick() is only called by the traffic thread; the strategy may be changed from any thread.
class LoadBalancer {
public:
    LoadBalancer(const Cluster& cluster, const Metrics& metrics, EventLog& events);

    std::optional<NodeId> pick();  // std::nullopt when no node is healthy

    void setStrategy(BalancingStrategy strategy) { strategy_ = strategy; }
    BalancingStrategy strategy() const { return strategy_; }

private:
    void runHealthCheckIfDue();

    const Cluster& cluster_;
    const Metrics& metrics_;
    EventLog& events_;
    std::atomic<BalancingStrategy> strategy_{BalancingStrategy::RoundRobin};
    std::vector<NodeId> healthyNodes_;
    Clock::time_point nextHealthCheck_{};
    std::size_t nextTurn_ = 0;  // round-robin position
};

}  // namespace netlab
