#pragma once

#include "core/blocking_queue.hpp"
#include "core/metrics.hpp"
#include "core/types.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <stop_token>
#include <thread>

namespace netlab {

// One server in the cluster. The network drops requests into the node's inbox, and the
// node's own worker thread processes them one at a time.
class Node {
public:
    Node(NodeId id, std::chrono::milliseconds serviceTime, Metrics& metrics);

    Node(const Node&) = delete;
    Node& operator=(const Node&) = delete;

    void start();  // boot the node; does nothing if it is already running
    void crash();  // every queued request is lost; the one in progress finishes first

    void receive(const Request& request);  // called by the network when a request arrives

    NodeId id() const { return id_; }
    bool isUp() const { return up_; }
    std::chrono::milliseconds serviceTime() const { return serviceTime_; }
    std::size_t queueLength() const { return inbox_.size(); }
    std::size_t queueCapacity() const { return inbox_.capacity(); }

private:
    void processRequests(std::stop_token stop);  // the worker thread

    const NodeId id_;
    const std::chrono::milliseconds serviceTime_;
    Metrics& metrics_;
    BlockingQueue<Request> inbox_;
    std::atomic<bool> up_{false};

    // Declared last, so it is destroyed first: std::jthread's destructor requests a stop and
    // joins the thread while the members it uses are still alive.
    std::jthread worker_;
};

}  // namespace netlab
