#include "core/event_log.hpp"

#include <chrono>
#include <iomanip>
#include <sstream>

namespace netlab {

EventLog::EventLog(std::size_t capacity) : capacity_(capacity) {}

void EventLog::add(const std::string& message) {
    // Format before taking the lock, to keep the critical section short.
    const double seconds = std::chrono::duration<double>(Clock::now() - start_).count();
    std::ostringstream entry;
    entry << std::fixed << std::setprecision(1) << std::setw(7) << seconds << "s  " << message;

    std::lock_guard lock(mutex_);
    entries_.push_back(entry.str());
    if (entries_.size() > capacity_) entries_.pop_front();
}

std::vector<std::string> EventLog::recent() const {
    std::lock_guard lock(mutex_);
    return {entries_.begin(), entries_.end()};
}

}  // namespace netlab
