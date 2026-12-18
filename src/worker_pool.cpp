
#include "server/worker_pool.hpp"

#include <cstdio>
#include <stdexcept>
#include <utility>

namespace http_server {

std::size_t WorkerPool::participantCount(std::size_t threads,
                                         std::size_t capacity) {
    const auto max = static_cast<std::size_t>(
        std::counting_semaphore<>::max());

    if (threads == 0 || capacity == 0 ||
        capacity > max || threads > max - capacity) {
        throw std::invalid_argument("Invalid worker pool size");
    }

    return threads + 1;
}

WorkerPool::WorkerPool(std::size_t threads_count, Handler handler,
                       std::size_t capacity)
    : tasks_(capacity, participantCount(threads_count, capacity)),
      handler_(std::move(handler)) {

    if (!handler_) {
        throw std::invalid_argument("Empty worker handler");
    }

    workers_.reserve(threads_count);

    try {
        for (std::size_t i = 0; i < threads_count; ++i) {
            workers_.emplace_back(
                &WorkerPool::workerLoop, this, i + 1);
        }
    } catch (...) {
        stop();
        throw;
    }
}

WorkerPool::~WorkerPool() {
    stop();
}

bool WorkerPool::submit(int client_fd) {
    unsigned expected = 0;

    if (!state_.compare_exchange_strong(expected, Submitting)) {
        return false;
    }

    const bool accepted = tasks_.try_push(client_fd, 0);

    if (accepted) {
        ready_.release();
    }

    state_.fetch_and(~Submitting);
    state_.notify_all();

    return accepted;
}

void WorkerPool::stop() {
    std::lock_guard lock(stop_mutex_);

    if (state_.fetch_or(Closed) & Closed) {
        return;
    }

    unsigned state = state_.load();

    while (state & Submitting) {
        state_.wait(state);
        state = state_.load();
    }

    ready_.release(
        static_cast<std::ptrdiff_t>(workers_.size()));

    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

void WorkerPool::workerLoop(std::size_t slot) {
    for (;;) {
        ready_.acquire();

        int client_fd;

        while (!tasks_.try_pop(client_fd, slot)) {
            if (state_.load() & Closed) {
                return;
            }

            std::this_thread::yield();
        }

        try {
            handler_(client_fd);
        } catch (...) {
            std::fputs("Worker handler failed\n", stderr);
        }
    }
}

} // namespace http_server
