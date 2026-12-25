#pragma once

#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/ObjectId.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

namespace yqlora {

class ReverbProbes;
struct AcousticSceneData;
struct ReverbProbeData;

} // namespace yqlora

namespace yqlora::editor {

class EditorSession;

// Запекание отзвука в пробы ReverbProbes из редактора. Геометрию берёт
// сразу (коллайдеры редактируемой сцены), долгий расчёт идёт в своём потоке,
// редактор не замирает. Готовые пробы пишутся в файл .yprobes рядом со
// сценой (или в прежний файл компонента) и ставятся в его data одной
// правкой, которую можно отменить. Одно запекание за раз.
class ReverbBaking {
public:
    explicit ReverbBaking(EditorSession& session);
    ~ReverbBaking();

    ReverbBaking(const ReverbBaking&) = delete;
    ReverbBaking& operator=(const ReverbBaking&) = delete;

    // Начать для probes. false - уже идёт другое, идёт Play, у сцены нет
    // файла или Steam Audio не готов.
    bool start(ReverbProbes& probes);

    bool running() const
    {
        return m_worker.joinable();
    }

    // Запекаются ли эти пробы.
    bool bakes(const ReverbProbes& probes) const;

    // 0..1.
    float progress() const
    {
        return m_progress;
    }

    void cancel();

    // Каждый кадр: запекание кончилось - записать файл и поставить его.
    void update();

private:
    void finish(const ReverbProbeData& data);

    EditorSession& m_session;
    NodeId m_node = 0;
    ComponentId m_component;
    std::unique_ptr<AcousticSceneData> m_geometry;
    std::thread m_worker;
    std::atomic<bool> m_cancel{false};
    std::atomic<bool> m_done{false};
    std::atomic<float> m_progress{0.0f};
    std::mutex m_resultLock;
    std::unique_ptr<ReverbProbeData> m_result;
};

} // namespace yqlora::editor
