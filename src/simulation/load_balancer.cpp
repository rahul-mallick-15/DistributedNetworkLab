#include "simulation/load_balancer.hpp"

#include "core/config.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace netlab {

std::string_view nameOf(BalancingStrategy strategy) {
    return strategy == BalancingStrategy::RoundRobin ? "round-robin" : "least-connections";
}

LoadBalancer::LoadBalancer(const Cluster& cluster, const Metrics& metrics, EventLog& events)
    : cluster_(cluster), metrics_(metrics), events_(events) {}

std::optional<NodeId> LoadBalancer::pick() {
    runHealthCheckIfDue();
    if (healthyNodes_.empty()) return std::nullopt;

    if (strategy_ == BalancingStrategy::RoundRobin) {
        return healthyNodes_[nextTurn_++ % healthyNodes_.size()];
    }
    return *std::ranges::min_element(healthyNodes_, {}, [this](NodeId id) { return metrics_.inFlight(id); });
}

void LoadBalancer::runHealthCheckIfDue() {
    const Clock::time_point now = Clock::now();
    if (now < nextHealthCheck_) return;
    nextHealthCheck_ = now + config::kHealthCheckInterval;

    std::vector<NodeId> healthy = cluster_.reachableNodes();
    if (healthy == healthyNodes_) return;

    std::string message = "Health check: serving nodes are now";
    for (const NodeId id : healthy) message += " " + std::to_string(id);
    if (healthy.empty()) message += " none";
    events_.add(message);
    healthyNodes_ = std::move(healthy);
}

}  // namespace netlab
