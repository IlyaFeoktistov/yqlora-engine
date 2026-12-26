#pragma once

#include "yqlora/ai/AiSettings.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <string_view>
#include <vector>

namespace yqlora {

class Perceivable;
class Perception;

// Сколько раз в секунду восприятие смотрит вокруг.
inline constexpr float kPerceptionRate = 10.0f;

// Восприятие персонажей сцены: зрение раз в 1/kPerceptionRate секунды у
// каждого (вразброс по кадрам), шумы - сразу, когда их сделали.
class YQLORA_API AiWorld final : public SceneSystem {
public:
    YQLORA_TYPE(AiWorld, SceneSystem)

    explicit AiWorld(Scene& scene);

    void update(float deltaSeconds) override;
    void drawDebug(DebugLines& lines, const DebugChannels& channels) override;
    void addDebugChannels(DebugChannels& channels) const override;

    // Шум в точке position, слышный на loudness метров (сквозь стену - меньше);
    // source - кто шумел, может быть пусто.
    void noise(const Vec3& position, float loudness, NodeRef source = {});

    // Отношение фракции from к фракции to по настройкам проекта.
    Attitude attitude(std::string_view from, std::string_view to) const;

    void add(Perception& perception);
    void remove(Perception& perception);
    void add(Perceivable& target);
    void remove(Perceivable& target);

private:
    void look(Perception& perception, float elapsed);
    void writeBlackboard(Perception& perception) const;
    bool lineOfSight(const Perception& perception, const Vec3& from, const Vec3& to, NodeRef target) const;

    // Недавние шумы для отладочной отрисовки.
    struct HeardNoise {
        Vec3 position{0.0f};
        float loudness = 0.0f;
        double time = 0.0;
    };

    std::vector<HeardNoise> m_noises;
    std::vector<Perception*> m_perceptions;
    std::vector<Perceivable*> m_targets;
    double m_time = 0.0;
    float m_nextPhase = 0.0f;
};

} // namespace yqlora
