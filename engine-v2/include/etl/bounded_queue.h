#pragma once
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <optional>
#include <queue>

namespace etl {

// Thread-safe FIFO queue with a size limit.
//   push() waits while the queue is full  -> a slow database slows the reader
//                                            down instead of filling memory
//   pop()  waits while the queue is empty
//   close() wakes everyone: push() then refuses items, and pop() hands out what
//           is left before returning nullopt
template <typename T>
class BoundedQueue {
public:
    explicit BoundedQueue(std::size_t capacity) : capacity_(capacity ? capacity : 1) {}

    BoundedQueue(const BoundedQueue&) = delete;
    BoundedQueue& operator=(const BoundedQueue&) = delete;

    // Returns false if the queue was closed, in which case the item is dropped.
    bool push(T item) {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            not_full_.wait(lock, [this] { return items_.size() < capacity_ || closed_; });
            if (closed_) return false;
            items_.push(std::move(item));
        }
        not_empty_.notify_one();
        return true;
    }

    // Returns nullopt only when the queue is closed AND empty.
    std::optional<T> pop() {
        std::optional<T> item;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            not_empty_.wait(lock, [this] { return !items_.empty() || closed_; });
            if (items_.empty()) return std::nullopt;
            item.emplace(std::move(items_.front()));
            items_.pop();
        }
        not_full_.notify_one();
        return item;
    }

    void close() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            closed_ = true;
        }
        not_empty_.notify_all();
        not_full_.notify_all();
    }

private:
    const std::size_t capacity_;
    std::mutex mutex_;
    std::condition_variable not_empty_;
    std::condition_variable not_full_;
    std::queue<T> items_;
    bool closed_ = false;
};

}  // namespace etl
