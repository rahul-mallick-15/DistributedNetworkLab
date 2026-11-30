#include "network/node.hpp"

#include "core/config.hpp"

#include <algorithm>
#include <optional>
#include <vector>

namespace netlab {

Node::Node(NodeId id, std::chrono::milliseconds serviceTime, Metrics& metrics)
    : id_(id), serviceTime_(serviceTime), metrics_(metrics), inbox_(config::kQueueCapacity) {}

void Node::start() {
    if (up_) return;
    inbox_.reopen();
    worker_ = std::jthread([this](std::stop_token stop) { processRequests(stop); });
    up_ = true;
}

void Node::crash() {
    if (!up_) return;
    up_ = false;
    for ([[maybe_unused]] const Request& lost : inbox_.close()) {
        metrics_.onDropped(id_, DropReason::NodeDown);
    }
    worker_.request_stop();  // wakes the worker if it is waiting for work
    worker_.join();
}

void Node::receive(const Request& request) {
    using PushResult = BlockingQueue<Request>::PushResult;
    switch (inbox_.tryPush(request)) {
        case PushResult::Accepted: break;
        case PushResult::Full: metrics_.onDropped(id_, DropReason::Overloaded); break;
        case PushResult::Closed: metrics_.onDropped(id_, DropReason::NodeDown); break;
    }
}

void Node::processRequests(std::stop_token stop) {
    // A node serves one request at a time: each request starts when it arrives or when the
    // previous one is finished, whichever is later. Tracking this "busy until" time, instead
    // of sleeping a fixed amount per request, keeps throughput and latency exact even when
    // the operating system wakes the thread up a few milliseconds late.
    Clock::time_point busyUntil = Clock::now();
    while (const std::optional<Request> request = inbox_.pop(stop)) {
        busyUntil = std::max(busyUntil, request->arrivesAt) + serviceTime_;
        std::this_thread::sleep_until(busyUntil);  // the simulated work
        metrics_.onCompleted(id_, busyUntil - request->createdAt);
    }
}

}  // namespace netlab
