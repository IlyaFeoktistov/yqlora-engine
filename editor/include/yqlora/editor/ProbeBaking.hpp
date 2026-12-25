#pragma once

#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/ObjectId.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

namespace yqlora {

class AcousticProbes;
struct AcousticSceneData;
struct AcousticProbeData;

} // namespace yqlora

namespace yqlora::editor {

class EditorSession;

// Запекание отзвука в пробы AcousticProbes из редактора. Геометрию берёт
// сразу (коллайдеры редактируемой сцены), долгий расчёт идёт в своём потоке,
// редактор не замирает. Готовые пробы пишутся в файл .yprobes рядом со
// сценой (или в прежний файл компонента) и ставятся в его data одной
// правкой, которую можно отменить. Одно запекание за раз.
class ProbeBaking {
public:
    explicit ProbeBaking(EditorSession& session);
    ~ProbeBaking();

    ProbeBaking(const ProbeBaking&) = delete;
    ProbeBaking& operator=(const ProbeBaking&) = delete;

    // Начать для probes. false - уже идёт другое, идёт Play, у сцены нет
    // файла или Steam Audio не готов.
    bool start(AcousticProbes& probes);

    bool running() const
    {
        return m_worker.joinable();
    }

    // Запекаются ли эти пробы.
    bool bakes(const AcousticProbes& probes) const;

    // 0..1.
    float progress() const
    {
        return m_progress;
    }

    void cancel();

    // Каждый кадр: запекание кончилось - записать файл и поставить его.
    void update();

private:
    void finish(const AcousticProbeData& data);

    EditorSession& m_session;
    NodeId m_node = 0;
    ComponentId m_component;
    std::unique_ptr<AcousticSceneData> m_geometry;
    std::thread m_worker;
    std::atomic<bool> m_cancel{false};
    std::atomic<bool> m_done{false};
    std::atomic<float> m_progress{0.0f};
    std::mutex m_resultLock;
    std::unique_ptr<AcousticProbeData> m_result;
};

} // namespace yqlora::editor
