// Self-contained checks for the simulator; no test framework needed.
// Run the executable: it reports each failure with its line number and exits non-zero.

#include "core/blocking_queue.hpp"
#include "core/metrics.hpp"
#include "network/node.hpp"
#include "network/topology.hpp"
#include "simulation/simulation.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <optional>
#include <source_location>
#include <stop_token>
#include <string_view>
#include <thread>
#include <vector>

namespace {

using namespace netlab;
using namespace std::chrono_literals;

int failures = 0;

void check(bool condition, std::string_view description,
           std::source_location where = std::source_location::current()) {
    if (condition) return;
    ++failures;
    std::cerr << where.file_name() << ':' << where.line() << ": FAILED: " << description << '\n';
}

Topology gridWith(int nodes) {
    Topology topology;
    for (NodeId id = 1; id <= nodes; ++id) topology.addNode(id);
    return topology;
}

bool everyoneAlive(NodeId) { return true; }

void routingTakesTheFewestHops() {
    const Topology topology = gridWith(6);
    check(topology.shortestPath(kGatewayId, 5, everyoneAlive) == std::vector<NodeId>{kGatewayId, 2, 5},
          "gateway -> 2 -> 5 is the shortest route to node 5");
}

void routingDetoursAroundDeadNodes() {
    const Topology topology = gridWith(6);
    const std::vector<NodeId> route = topology.shortestPath(kGatewayId, 5, [](NodeId id) { return id != 2; });
    check(route.size() == 4, "the detour around node 2 costs one extra hop");
    check(std::ranges::find(route, 2) == route.end(), "the detour does not pass through node 2");
}

void deadDestinationIsStillRoutable() {
    const Topology topology = gridWith(6);
    check(!topology.shortestPath(kGatewayId, 5, [](NodeId id) { return id != 5; }).empty(),
          "requests can travel to a dead node (and are lost there)");
}

void partitionCutsOffTheLowerRows() {
    Topology topology = gridWith(6);
    topology.setPartitioned(true);
    check(topology.shortestPath(kGatewayId, 4, everyoneAlive).empty(), "node 4 is unreachable");
    check(topology.reachableFrom(kGatewayId, everyoneAlive) == std::vector<NodeId>{1, 2, 3},
          "only the first row is reachable");
}

void queueRejectsWhenFullOrClosed() {
    using PushResult = BlockingQueue<int>::PushResult;
    BlockingQueue<int> queue(2);
    check(queue.tryPush(1) == PushResult::Accepted, "a push into an empty queue is accepted");
    queue.tryPush(2);
    check(queue.tryPush(3) == PushResult::Full, "a push into a full queue is rejected");
    check(queue.close() == std::vector<int>{1, 2}, "close() hands back the queued items in order");
    check(queue.tryPush(4) == PushResult::Closed, "a push into a closed queue is rejected");
}

void popReturnsWhenAStopIsRequested() {
    BlockingQueue<int> queue(1);
    std::optional<int> result = 42;
    std::jthread consumer([&](std::stop_token stop) { result = queue.pop(stop); });
    std::this_thread::sleep_for(20ms);
    consumer.request_stop();
    consumer.join();
    check(!result.has_value(), "a waiting pop() gives up when its thread is asked to stop");
}

void crashLosesQueuedRequests() {
    Metrics metrics;
    Node node(1, 50ms, metrics);
    node.start();
    for (std::uint64_t id = 1; id <= 5; ++id) {
        metrics.onSent(1);
        node.receive({.id = id, .target = 1, .createdAt = Clock::now(), .arrivesAt = Clock::now()});
    }
    node.crash();

    const RequestCounters counters = metrics.counters();
    check(counters.droppedNodeDown >= 4, "the requests still queued are lost in the crash");
    check(counters.completed + counters.droppedNodeDown == 5, "every request either completed or was dropped");
    check(metrics.inFlight(1) == 0, "nothing is left in flight");
}

void everyRequestEndsExactlyOnce() {
    Simulation simulation;
    simulation.trafficSpike();
    std::this_thread::sleep_for(200ms);
    simulation.toggleNode(3);       // crash a node that has requests queued...
    simulation.togglePartition();   // ...and cut part of the cluster off
    std::this_thread::sleep_for(800ms);
    simulation.togglePause();

    // With the traffic stopped, every request must drain to "completed" or "dropped".
    SimulationSnapshot snapshot = simulation.snapshot();
    for (int attempt = 0; attempt < 100 && snapshot.counters.inFlight() > 0; ++attempt) {
        std::this_thread::sleep_for(50ms);
        snapshot = simulation.snapshot();
    }
    check(snapshot.counters.sent > 1000, "traffic was generated");
    check(snapshot.counters.inFlight() == 0, "no request is stuck in flight");
    check(std::ranges::all_of(snapshot.nodes, [](const NodeSnapshot& node) { return node.inFlight == 0; }),
          "each node's in-flight counter is back to zero (no request counted twice or lost)");
    check(snapshot.counters.droppedNodeDown > 0, "the crash lost requests");
    check(snapshot.counters.droppedUnreachable + snapshot.counters.droppedOverloaded > 0,
          "the partition caused failures");
}

}  // namespace

int main() {
    routingTakesTheFewestHops();
    routingDetoursAroundDeadNodes();
    deadDestinationIsStillRoutable();
    partitionCutsOffTheLowerRows();
    queueRejectsWhenFullOrClosed();
    popReturnsWhenAStopIsRequested();
    crashLosesQueuedRequests();
    everyRequestEndsExactlyOnce();

    if (failures == 0) std::cout << "All tests passed\n";
    return failures == 0 ? 0 : 1;
}
