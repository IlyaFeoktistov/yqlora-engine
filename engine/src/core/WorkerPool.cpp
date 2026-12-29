#include "yqlora/core/WorkerPool.hpp"

#include "yqlora/debug/Profiler.hpp"

#include <algorithm>
#include <format>

namespace yqlora {

WorkerPool::WorkerPool(std::size_t threads)
{
    if (threads == 0) {
        const std::size_t cores = std::thread::hardware_concurrency();
        threads = std::max<std::size_t>(cores > 1 ? cores - 1 : 1, 1);
    }
    m_workers.reserve(threads);
    for (std::size_t i = 0; i < threads; ++i) {
        m_workers.emplace_back([this, i](std::stop_token stop) {
            profiler().nameThread(std::format("Worker {}", i + 1));
            work(stop);
        });
    }
}

WorkerPool::~WorkerPool()
{
    for (std::jthread& worker : m_workers) {
        worker.request_stop();
    }
    m_ready.notify_all();
    m_workers.clear();
}

void WorkerPool::post(std::function<void()> task)
{
    {
        const std::scoped_lock lock(m_mutex);
        m_tasks.push_back(std::move(task));
    }
    m_ready.notify_one();
}

void WorkerPool::work(std::stop_token stop)
{
    while (true) {
        std::function<void()> task;
        {
            std::unique_lock lock(m_mutex);
            if (!m_ready.wait(lock, stop, [this] {
                    return !m_tasks.empty();
                })) {
                return;
            }
            task = std::move(m_tasks.front());
            m_tasks.pop_front();
        }
        YQLORA_PROFILE_ZONE("Task");
        task();
    }
}

} // namespace yqlora
