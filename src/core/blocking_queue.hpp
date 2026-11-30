#pragma once

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <iterator>
#include <mutex>
#include <optional>
#include <stop_token>
#include <vector>

namespace netlab {

// A bounded, thread-safe FIFO queue for producer/consumer hand-off.
//
//  - tryPush() never blocks. If the queue is full or closed it says so, and the caller
//    decides what to do (the simulation drops the request).
//  - pop() blocks until an item arrives, or returns std::nullopt as soon as the consumer
//    thread is asked to stop. That makes shutdown clean: no flags, no "poison pill" items.
//  - close() rejects every later push and hands back whatever was still queued.
template <typename T>
class BlockingQueue {
public:
    enum class PushResult { Accepted, Full, Closed };

    explicit BlockingQueue(std::size_t capacity) : capacity_(capacity) {}

    PushResult tryPush(T item) {
        {
            std::lock_guard lock(mutex_);
            if (closed_) return PushResult::Closed;
            if (items_.size() >= capacity_) return PushResult::Full;
            items_.push_back(std::move(item));
        }
        // Notify after unlocking, so the woken consumer does not immediately block on the mutex.
        itemAvailable_.notify_one();
        return PushResult::Accepted;
    }

    std::optional<T> pop(std::stop_token stop) {
        std::unique_lock lock(mutex_);
        // Sleeps until the predicate holds or a stop is requested (C++20 interruptible wait).
        itemAvailable_.wait(lock, stop, [this] { return !items_.empty(); });
        if (stop.stop_requested()) return std::nullopt;

        T item = std::move(items_.front());
        items_.pop_front();
        return item;
    }

    std::vector<T> close() {
        std::lock_guard lock(mutex_);
        closed_ = true;
        std::vector<T> remaining(std::make_move_iterator(items_.begin()),
                                 std::make_move_iterator(items_.end()));
        items_.clear();
        return remaining;
    }

    void reopen() {
        std::lock_guard lock(mutex_);
        closed_ = false;
    }

    std::size_t size() const {
        std::lock_guard lock(mutex_);
        return items_.size();
    }

    std::size_t capacity() const { return capacity_; }

private:
    mutable std::mutex mutex_;
    std::condition_variable_any itemAvailable_;  // "_any" because it can also wait on a stop_token
    std::deque<T> items_;
    const std::size_t capacity_;
    bool closed_ = false;
};

}  // namespace netlab
