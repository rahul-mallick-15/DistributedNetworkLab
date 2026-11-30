#pragma once

#include "core/config.hpp"
#include "core/types.hpp"

#include <cstddef>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace netlab {

// The most recent things that happened, shown at the bottom of the dashboard.
// Thread-safe: the UI thread and the load balancer's health checks both write to it.
class EventLog {
public:
    explicit EventLog(std::size_t capacity = config::kEventLogSize);

    void add(const std::string& message);
    std::vector<std::string> recent() const;  // oldest first

private:
    mutable std::mutex mutex_;
    std::deque<std::string> entries_;
    const std::size_t capacity_;
    const Clock::time_point start_ = Clock::now();
};

}  // namespace netlab
