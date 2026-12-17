#include "server/worker_pool.hpp"

namespace http_server {

WorkerPool::WorkerPool(std::size_t threads_count) {
    // Создаём нужное количество потоков, каждый крутится в workerLoop
    for (std::size_t i = 0; i < threads_count; ++i) {
        workers_.emplace_back(&WorkerPool::workerLoop, this);
    }
}

WorkerPool::~WorkerPool() {
    stop();
}

void WorkerPool::submit(std::function<void()> task) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stop_) {
            return;  // пул уже остановлен, задачи не принимаем
        }
        tasks_.push(std::move(task));
    }
    cv_.notify_one();  // будим один поток, чтобы он взял задачу
}

void WorkerPool::stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stop_) {
            return;  // уже останавливали
        }
        stop_ = true;
    }
    cv_.notify_all();  // будим все потоки, чтобы они вышли из цикла
    for (std::thread& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

void WorkerPool::workerLoop() {
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            // Ждём, пока появится задача или пул остановят
            cv_.wait(lock, [this]() {
                return stop_ || !tasks_.empty();
            });
            // Если остановили и задач не осталось — выходим
            if (stop_ && tasks_.empty()) {
                return;
            }
            task = std::move(tasks_.front());
            tasks_.pop();
        }
        // Выполняем задачу без блокировки, чтобы другие потоки не ждали
        task();
    }
}

}  // namespace http_server
