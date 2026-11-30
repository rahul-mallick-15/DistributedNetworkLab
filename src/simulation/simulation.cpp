#include "simulation/simulation.hpp"

#include "core/config.hpp"

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

namespace netlab {

namespace {
std::string nodeName(NodeId id) {
    return "Node " + std::to_string(id);
}
}  // namespace

Simulation::Simulation()
    : cluster_(metrics_, config::kInitialNodes),
      network_(cluster_, metrics_),
      balancer_(cluster_, metrics_, events_),
      traffic_(balancer_, network_, metrics_) {
    events_.add("Simulation started: " + std::to_string(config::kInitialNodes) + " nodes, " +
                std::to_string(config::kDefaultTrafficRate) + " req/s");
}

void Simulation::toggleNode(NodeId id) {
    if (id < 1 || id > cluster_.size()) return;
    if (cluster_.isUp(id)) {
        cluster_.crash(id);
        events_.add(nodeName(id) + " crashed");
    } else {
        cluster_.restart(id);
        events_.add(nodeName(id) + " restarted");
    }
}

void Simulation::addNode() {
    if (const std::optional<NodeId> id = cluster_.addNode()) {
        events_.add(nodeName(*id) + " joined the cluster");
    } else {
        events_.add("The cluster is full (" + std::to_string(config::kMaxNodes) + " nodes)");
    }
}

void Simulation::crashRandomNode() {
    std::vector<NodeId> running;
    for (NodeId id = 1; id <= cluster_.size(); ++id) {
        if (cluster_.isUp(id)) running.push_back(id);
    }
    if (running.empty()) {
        events_.add("Chaos monkey: no running node left to crash");
        return;
    }
    std::uniform_int_distribution<std::size_t> pick(0, running.size() - 1);
    const NodeId victim = running[pick(random_)];
    cluster_.crash(victim);
    events_.add("Chaos monkey crashed " + nodeName(victim));
}

void Simulation::restartAllNodes() {
    int restarted = 0;
    for (NodeId id = 1; id <= cluster_.size(); ++id) {
        if (!cluster_.isUp(id)) {
            cluster_.restart(id);
            ++restarted;
        }
    }
    events_.add(restarted == 0 ? "All nodes are already running"
                               : "Restarted " + std::to_string(restarted) + " node(s)");
}

void Simulation::trafficSpike() {
    traffic_.burst(config::kSpikeSize);
    events_.add("Traffic spike: " + std::to_string(config::kSpikeSize) + " extra requests");
}

void Simulation::toggleBalancingStrategy() {
    const BalancingStrategy next = balancer_.strategy() == BalancingStrategy::RoundRobin
                                       ? BalancingStrategy::LeastConnections
                                       : BalancingStrategy::RoundRobin;
    balancer_.setStrategy(next);
    events_.add("Load balancer switched to " + std::string(nameOf(next)));
}

void Simulation::togglePartition() {
    const bool partitioned = !cluster_.isPartitioned();
    cluster_.setPartitioned(partitioned);
    events_.add(partitioned ? "Network partition: rows below the first are cut off from the gateway"
                            : "Network partition healed");
}

void Simulation::toggleSlowNetwork() {
    const bool slow = !network_.isSlow();
    network_.setSlow(slow);
    events_.add(slow ? "Network slowed down: +" + std::to_string(config::kSlowNetworkHopLatency.count()) +
                           " ms per hop"
                     : "Network latency back to normal");
}

void Simulation::togglePause() {
    const bool paused = !traffic_.isPaused();
    traffic_.setPaused(paused);
    events_.add(paused ? "Traffic paused" : "Traffic resumed");
}

void Simulation::changeTrafficRate(int delta) {
    const int rate = std::clamp(traffic_.rate() + delta, 0, config::kMaxTrafficRate);
    traffic_.setRate(rate);
    events_.add("Traffic rate set to " + std::to_string(rate) + " req/s");
}

SimulationSnapshot Simulation::snapshot() {
    updateRates();

    SimulationSnapshot snapshot{
        .nodes = cluster_.nodeSnapshots(),
        .links = cluster_.linkSnapshots(),
        .counters = metrics_.counters(),
        .throughput = throughput_,
        .averageLatencyMs = averageLatencyMs_,
        .maxLatencyMs = maxLatencyMs_,
        .balancer = std::string(nameOf(balancer_.strategy())),
        .trafficRate = traffic_.rate(),
        .paused = traffic_.isPaused(),
        .slowNetwork = network_.isSlow(),
        .partitioned = cluster_.isPartitioned(),
        .events = events_.recent(),
    };
    for (LinkSnapshot& link : snapshot.links) {
        link.messagesPerSecond = linkMessagesPerSecond_[{link.from, link.to}];
    }
    return snapshot;
}

void Simulation::updateRates() {
    const Clock::time_point now = Clock::now();
    const double seconds = std::chrono::duration<double>(now - window_.start).count();
    if (seconds < 1.0) return;

    const RequestCounters counters = metrics_.counters();
    const std::uint64_t completed = counters.completed - window_.completed;
    const std::uint64_t latencyMicros = counters.totalLatencyMicros - window_.totalLatencyMicros;

    throughput_ = static_cast<double>(completed) / seconds;
    averageLatencyMs_ = completed == 0 ? 0.0 : static_cast<double>(latencyMicros) / 1000.0 / static_cast<double>(completed);
    maxLatencyMs_ = std::chrono::duration<double, std::milli>(metrics_.takeMaxLatency()).count();
    for (const LinkSnapshot& link : cluster_.linkSnapshots()) {
        const double messages = static_cast<double>(metrics_.takeLinkTraffic(link.from, link.to));
        linkMessagesPerSecond_[{link.from, link.to}] = static_cast<std::uint64_t>(messages / seconds);
    }
    window_ = {.start = now, .completed = counters.completed, .totalLatencyMicros = counters.totalLatencyMicros};
}

}  // namespace netlab
