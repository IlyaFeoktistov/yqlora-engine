#pragma once

#include "yqlora/scene/NodeId.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace yqlora {

class NavigationRegion3D;
struct NavigationBakeInput;
struct NavigationMeshData;

} // namespace yqlora

namespace yqlora::editor {

class EditorSession;

// Запекание карты навигации области из редактора. Коллайдеры берёт сразу (из
// физики редактируемой сцены), Recast считает в своём потоке, редактор не
// замирает. Готовая карта пишется в .ynavmesh рядом со сценой (или в прежний
// файл области) и ставится в её map одной правкой, которую можно отменить.
// Одно запекание за раз.
class NavigationBaking {
public:
    explicit NavigationBaking(EditorSession& session);
    ~NavigationBaking();

    NavigationBaking(const NavigationBaking&) = delete;
    NavigationBaking& operator=(const NavigationBaking&) = delete;

    // false - уже идёт другое, идёт Play или у сцены нет файла.
    bool start(NavigationRegion3D& region);

    bool running() const
    {
        return m_worker.joinable();
    }

    bool bakes(const NavigationRegion3D& region) const;

    // 0..1.
    float progress() const
    {
        return m_progress;
    }

    void cancel();

    // Каждый кадр: запекание кончилось - записать файл и поставить его.
    void update();

private:
    void finish(const NavigationMeshData& data);

    EditorSession& m_session;
    NodeId m_region = 0;
    std::unique_ptr<NavigationBakeInput> m_input;
    std::thread m_worker;
    std::atomic<bool> m_cancel{false};
    std::atomic<bool> m_done{false};
    std::atomic<float> m_progress{0.0f};
    std::mutex m_resultLock;
    std::unique_ptr<NavigationMeshData> m_result;
    std::string m_error;
};

} // namespace yqlora::editor
