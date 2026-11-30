#include "network/network.hpp"

#include "core/config.hpp"

#include <chrono>
#include <cstddef>

namespace netlab {

Network::Network(Cluster& cluster, Metrics& metrics)
    : cluster_(cluster),
      metrics_(metrics),
      dispatcher_([this](std::stop_token stop) { deliverArrivals(stop); }) {}

void Network::send(Request request) {
    const std::vector<NodeId> route = cluster_.routeTo(request.target);
    if (route.empty()) {
        metrics_.onDropped(request.target, DropReason::Unreachable);
        return;
    }

    {
        std::lock_guard lock(mutex_);
        Clock::duration travelTime{};
        for (std::size_t hop = 1; hop < route.size(); ++hop) {
            travelTime += hopLatency();
            metrics_.onLinkUsed(route[hop - 1], route[hop]);
        }
        request.arrivesAt = request.createdAt + travelTime;
        onTheWire_.push(request);
    }
    // The dispatcher may be sleeping until a later arrival; let it re-check the earliest one.
    wakeUp_.notify_one();
}

Clock::duration Network::hopLatency() {
    std::uniform_int_distribution<long long> jitterMicros(0, config::kHopJitter.count());
    Clock::duration latency = config::kHopLatency + std::chrono::microseconds{jitterMicros(random_)};
    if (slow_) latency += config::kSlowNetworkHopLatency;
    return latency;
}

void Network::deliverArrivals(std::stop_token stop) {
    std::unique_lock lock(mutex_);
    while (!stop.stop_requested()) {
        if (onTheWire_.empty()) {
            wakeUp_.wait(lock, stop, [this] { return !onTheWire_.empty(); });
            continue;
        }

        const Clock::time_point nextArrival = onTheWire_.top().arrivesAt;
        if (Clock::now() < nextArrival) {
            // Sleep until the next arrival is due, unless an even earlier request is sent meanwhile.
            wakeUp_.wait_until(lock, stop, nextArrival,
                               [&] { return onTheWire_.top().arrivesAt < nextArrival; });
            continue;
        }

        const Request request = onTheWire_.top();
        onTheWire_.pop();
        lock.unlock();  // never hold our lock while calling into another component
        cluster_.deliver(request);
        lock.lock();
    }
}

}  // namespace netlab
