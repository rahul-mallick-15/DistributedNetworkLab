#pragma once

#include "core/config.hpp"
#include "core/types.hpp"

#include <array>
#include <atomic>
#include <cstdint>

namespace netlab {

// Counters shared by every thread in the simulation.
//
// Lock-free: each counter is a std::atomic, so recording an event never blocks the
// threads doing the real work, and no lock can ever be held in the wrong order.
class Metrics {
public:
    // Request life cycle: a request is sent once, then completed or dropped once.
    void onSent(NodeId target);
    void onRejected();  // sent, but no healthy node was available to take it
    void onCompleted(NodeId target, Clock::duration latency);
    void onDropped(NodeId target, DropReason reason);

    void onLinkUsed(NodeId from, NodeId to);

    RequestCounters counters() const;
    int inFlight(NodeId node) const;  // sent to the node and not yet completed or dropped
    std::uint64_t completedBy(NodeId node) const;

    // Read-and-reset, used to measure "per second" values.
    Clock::duration takeMaxLatency();
    std::uint64_t takeLinkTraffic(NodeId from, NodeId to);

private:
    static constexpr int kIdCount = config::kMaxNodes + 1;  // the gateway plus every node

    struct NodeCounters {
        std::atomic<int> inFlight{0};
        std::atomic<std::uint64_t> completed{0};
    };

    std::atomic<std::uint64_t>& dropCounter(DropReason reason);
    static int linkIndex(NodeId from, NodeId to);

    std::atomic<std::uint64_t> sent_{0};
    std::atomic<std::uint64_t> completed_{0};
    std::atomic<std::uint64_t> droppedNodeDown_{0};
    std::atomic<std::uint64_t> droppedUnreachable_{0};
    std::atomic<std::uint64_t> droppedOverloaded_{0};
    std::atomic<std::uint64_t> totalLatencyMicros_{0};
    std::atomic<std::int64_t> maxLatencyMicros_{0};
    std::array<NodeCounters, kIdCount> nodes_{};
    std::array<std::atomic<std::uint64_t>, kIdCount * kIdCount> linkTraffic_{};
};

}  // namespace netlab
