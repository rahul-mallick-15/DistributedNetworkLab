#include "simulation/traffic_generator.hpp"

#include <chrono>
#include <optional>

namespace netlab {

namespace {
constexpr std::chrono::milliseconds kTick{10};
}

TrafficGenerator::TrafficGenerator(LoadBalancer& balancer, Network& network, Metrics& metrics)
    : balancer_(balancer),
      network_(network),
      metrics_(metrics),
      worker_([this](std::stop_token stop) { run(stop); }) {}

void TrafficGenerator::run(std::stop_token stop) {
    // The OS decides how long sleep_for() really sleeps, so measure the time that actually
    // passed and carry fractions of a request over to the next tick. That keeps the
    // long-run rate exact.
    double owed = 0.0;
    Clock::time_point lastTick = Clock::now();

    while (!stop.stop_requested()) {
        std::this_thread::sleep_for(kTick);
        const Clock::time_point now = Clock::now();
        const double elapsedSeconds = std::chrono::duration<double>(now - lastTick).count();
        lastTick = now;

        int count = pendingBurst_.exchange(0);
        if (!paused_) {
            owed += rate_ * elapsedSeconds;
            const int whole = static_cast<int>(owed);
            count += whole;
            owed -= whole;
        }
        sendRequests(count);
    }
}

void TrafficGenerator::sendRequests(int count) {
    for (int i = 0; i < count; ++i) {
        Request request{.id = nextRequestId_++, .createdAt = Clock::now()};

        const std::optional<NodeId> target = balancer_.pick();
        if (!target) {
            metrics_.onRejected();
            continue;
        }
        request.target = *target;
        metrics_.onSent(request.target);
        network_.send(request);
    }
}

}  // namespace netlab
