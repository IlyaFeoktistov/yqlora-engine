#pragma once

#include "yqlora/core/Export.hpp"

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace yqlora {

// Рабочие потоки для задач, которые не должны держать главный поток
// (загрузка файлов). Задачи берутся по порядку; деструктор дожидается
// начатых, а не начатые отбрасывает.
class YQLORA_API WorkerPool {
public:
    // threads 0 - по числу ядер без одного (главного), но хотя бы один.
    explicit WorkerPool(std::size_t threads = 0);
    ~WorkerPool();

    WorkerPool(const WorkerPool&) = delete;
    WorkerPool& operator=(const WorkerPool&) = delete;

    // Из любого потока. Задача не бросает исключений.
    void post(std::function<void()> task);

    std::size_t threads() const
    {
        return m_workers.size();
    }

private:
    void work(std::stop_token stop);

    std::mutex m_mutex;
    std::condition_variable_any m_ready;
    std::deque<std::function<void()>> m_tasks;
    // Последним: потоки уходят первыми, пока очередь ещё жива.
    std::vector<std::jthread> m_workers;
};

} // namespace yqlora
