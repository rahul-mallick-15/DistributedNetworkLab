#include "core/metrics.hpp"

#include <algorithm>
#include <chrono>

namespace netlab {

void Metrics::onSent(NodeId target) {
    sent_++;
    nodes_[target].inFlight++;
}

void Metrics::onRejected() {
    sent_++;
    droppedUnreachable_++;
}

void Metrics::onCompleted(NodeId target, Clock::duration latency) {
    const std::int64_t micros = std::chrono::duration_cast<std::chrono::microseconds>(latency).count();
    nodes_[target].inFlight--;
    nodes_[target].completed++;
    totalLatencyMicros_ += static_cast<std::uint64_t>(micros);
    completed_++;

    // Lock-free maximum: retry until our value is stored or a larger one is already there.
    // On failure, compare_exchange_weak reloads `currentMax` with the latest value.
    std::int64_t currentMax = maxLatencyMicros_.load();
    while (micros > currentMax && !maxLatencyMicros_.compare_exchange_weak(currentMax, micros)) {
    }
}

void Metrics::onDropped(NodeId target, DropReason reason) {
    nodes_[target].inFlight--;
    dropCounter(reason)++;
}

void Metrics::onLinkUsed(NodeId from, NodeId to) {
    linkTraffic_[linkIndex(from, to)]++;
}

RequestCounters Metrics::counters() const {
    // Load the "end of life" counters before `sent`. A request is always sent before it
    // ends, so this order guarantees sent >= completed + dropped while other threads keep
    // counting, and RequestCounters::inFlight() can never underflow.
    RequestCounters counters;
    counters.completed = completed_;
    counters.totalLatencyMicros = totalLatencyMicros_;
    counters.droppedNodeDown = droppedNodeDown_;
    counters.droppedUnreachable = droppedUnreachable_;
    counters.droppedOverloaded = droppedOverloaded_;
    counters.sent = sent_;
    return counters;
}

int Metrics::inFlight(NodeId node) const {
    return nodes_[node].inFlight;
}

std::uint64_t Metrics::completedBy(NodeId node) const {
    return nodes_[node].completed;
}

Clock::duration Metrics::takeMaxLatency() {
    return std::chrono::microseconds{maxLatencyMicros_.exchange(0)};
}

std::uint64_t Metrics::takeLinkTraffic(NodeId from, NodeId to) {
    return linkTraffic_[linkIndex(from, to)].exchange(0);
}

std::atomic<std::uint64_t>& Metrics::dropCounter(DropReason reason) {
    if (reason == DropReason::NodeDown) return droppedNodeDown_;
    if (reason == DropReason::Overloaded) return droppedOverloaded_;
    return droppedUnreachable_;
}

int Metrics::linkIndex(NodeId from, NodeId to) {
    return std::min(from, to) * kIdCount + std::max(from, to);  // links are undirected
}

}  // namespace netlab
