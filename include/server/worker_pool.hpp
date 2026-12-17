#pragma once
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace http_server {

// Пул рабочих потоков: берёт задачи из очереди и выполняет
class WorkerPool {
public:
    explicit WorkerPool(std::size_t threads_count);
    ~WorkerPool();

    WorkerPool(const WorkerPool&) = delete;
    WorkerPool& operator=(const WorkerPool&) = delete;

    // Положить задачу в очередь
    void submit(std::function<void()> task);

    // Остановить пул и дождаться завершения всех потоков
    void stop();

    // Сколько потоков в пуле
    std::size_t size() const { return workers_.size(); }

private:
    void workerLoop();

    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> tasks_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool stop_ = false;
};

}  // namespace http_server
