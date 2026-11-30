#pragma once

#include <chrono>
#include <cstdint>

namespace netlab {

using Clock = std::chrono::steady_clock;
using NodeId = int;

// Client traffic enters the network through the gateway. It routes requests but never
// processes them, and it never fails.
inline constexpr NodeId kGatewayId = 0;

struct Request {
    std::uint64_t id = 0;
    NodeId target = kGatewayId;     // the node chosen by the load balancer
    Clock::time_point createdAt{};  // when the client sent it
    Clock::time_point arrivesAt{};  // when the network delivers it to the target
};

enum class DropReason {
    NodeDown,     // the target crashed before it could finish the request
    Unreachable,  // no route from the gateway to the target, or no healthy node at all
    Overloaded,   // the target's queue was full
};

// Running totals of what happened to requests. Every request that is sent ends exactly
// once: it is either completed or dropped.
struct RequestCounters {
    std::uint64_t sent = 0;
    std::uint64_t completed = 0;
    std::uint64_t droppedNodeDown = 0;
    std::uint64_t droppedUnreachable = 0;
    std::uint64_t droppedOverloaded = 0;
    std::uint64_t totalLatencyMicros = 0;  // summed over all completed requests

    std::uint64_t dropped() const { return droppedNodeDown + droppedUnreachable + droppedOverloaded; }
    std::uint64_t inFlight() const { return sent - completed - dropped(); }
};

}  // namespace netlab
