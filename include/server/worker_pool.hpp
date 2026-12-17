
#pragma once

#include "server/mpmc_queue.hpp"

#include <atomic>
#include <cstddef>
#include <functional>
#include <mutex>
#include <semaphore>
#include <thread>
#include <vector>

namespace http_server {

class WorkerPool {
public:
    using Handler = std::function<void(int)>;

    WorkerPool(std::size_t threads_count, Handler handler,
               std::size_t capacity = 1024);

    ~WorkerPool();

    WorkerPool(const WorkerPool&) = delete;
    WorkerPool& operator=(const WorkerPool&) = delete;

    // One active submitter; false means ownership stays with caller.
    bool submit(int client_fd);

    // Call only from outside worker threads.
    void stop();

    std::size_t size() const { return workers_.size(); }

private:
    static constexpr unsigned Closed = 1;
    static constexpr unsigned Submitting = 2;

    static std::size_t participantCount(std::size_t threads,
                                        std::size_t capacity);

    void workerLoop(std::size_t slot);

    MpmcQueue tasks_;
    Handler handler_;

    std::counting_semaphore<> ready_{0};
    std::atomic<unsigned> state_{0};

    std::mutex stop_mutex_;
    std::vector<std::thread> workers_;
};

} // namespace http_server
