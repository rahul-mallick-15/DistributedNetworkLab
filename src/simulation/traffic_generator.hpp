#pragma once

#include "core/config.hpp"
#include "core/metrics.hpp"
#include "network/network.hpp"
#include "simulation/load_balancer.hpp"

#include <atomic>
#include <cstdint>
#include <stop_token>
#include <thread>

namespace netlab {

// The clients: a thread that sends a steady stream of requests (`rate` per second) plus
// on-demand bursts. The load balancer picks a node for each request, then the request is
// sent over the network.
class TrafficGenerator {
public:
    TrafficGenerator(LoadBalancer& balancer, Network& network, Metrics& metrics);

    TrafficGenerator(const TrafficGenerator&) = delete;
    TrafficGenerator& operator=(const TrafficGenerator&) = delete;

    void setRate(int requestsPerSecond) { rate_ = requestsPerSecond; }
    int rate() const { return rate_; }
    void setPaused(bool paused) { paused_ = paused; }
    bool isPaused() const { return paused_; }
    void burst(int requests) { pendingBurst_ += requests; }  // sent on the next tick, even when paused

private:
    void run(std::stop_token stop);  // the traffic thread
    void sendRequests(int count);

    LoadBalancer& balancer_;
    Network& network_;
    Metrics& metrics_;
    std::atomic<int> rate_{config::kDefaultTrafficRate};
    std::atomic<bool> paused_{false};
    std::atomic<int> pendingBurst_{0};
    std::uint64_t nextRequestId_ = 1;

    // Declared last: started after, and stopped before, everything it uses.
    std::jthread worker_;
};

}  // namespace netlab
