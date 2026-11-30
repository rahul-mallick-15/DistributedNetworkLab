#pragma once

#include "core/metrics.hpp"
#include "core/types.hpp"
#include "network/cluster.hpp"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <queue>
#include <random>
#include <stop_token>
#include <thread>
#include <vector>

namespace netlab {

// The wires between the machines.
//
// send() finds the shortest route from the gateway to the request's target and works out
// when the request will arrive: every hop adds latency. Until then the request is "on the
// wire", waiting in a priority queue ordered by arrival time. A dispatcher thread sleeps
// until the next arrival is due and hands that request to its target node.
class Network {
public:
    Network(Cluster& cluster, Metrics& metrics);

    Network(const Network&) = delete;
    Network& operator=(const Network&) = delete;

    void send(Request request);

    void setSlow(bool slow) { slow_ = slow; }  // adds config::kSlowNetworkHopLatency per hop
    bool isSlow() const { return slow_; }

private:
    struct ArrivesLater {
        bool operator()(const Request& a, const Request& b) const { return a.arrivesAt > b.arrivesAt; }
    };

    Clock::duration hopLatency();                // the caller must hold mutex_
    void deliverArrivals(std::stop_token stop);  // the dispatcher thread

    Cluster& cluster_;
    Metrics& metrics_;
    std::atomic<bool> slow_{false};

    std::mutex mutex_;
    std::condition_variable_any wakeUp_;
    std::priority_queue<Request, std::vector<Request>, ArrivesLater> onTheWire_;  // earliest on top
    std::mt19937 random_{std::random_device{}()};

    // Declared last: started after, and stopped before, everything it uses.
    std::jthread dispatcher_;
};

}  // namespace netlab
