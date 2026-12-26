#pragma once

#include "yqlora/ai/AiSettings.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/scene/Layers.hpp"

#include <string>
#include <vector>

namespace yqlora {

inline constexpr float kDefaultSightRange = 15.0f;
// Весь угол конуса, градусы.
inline constexpr float kDefaultSightAngle = 120.0f;
inline constexpr Vec3 kDefaultEyeOffset{0.0f, 1.6f, 0.0f};
inline constexpr float kDefaultNoticeSeconds = 0.25f;
// Во сколько раз дольше замечается цель на краю поля зрения, чем прямо перед глазами.
inline constexpr float kEdgeNoticeFactor = 3.0f;
inline constexpr float kDefaultWallDamping = 0.5f;
inline constexpr float kDefaultMemorySeconds = 5.0f;

// Что персонаж видит, слышит и помнит. Видит узлы с Perceivable в конусе
// глаз, если их не закрывает стена (луч через физику по sightMask); цель на
// краю поля зрения замечает дольше, чем прямо перед собой. Слышит шумы
// AiWorld::noise, если шум громче расстояния до него (громкость в метрах);
// стена между ними делит громкость на wallDamping. Помнит, где последний
// раз видел цель, memorySeconds после того, как потерял её из виду.
//
// Если на узле есть BehaviorAgent, восприятие пишет на его доску:
// targetKey - ближайшая видимая цель с отношением targetAttitude (пусто -
// никого не видно), lastKnownKey - где такую цель видели последний раз,
// heardKey - откуда донёсся последний шум.
class YQLORA_API Perception final : public Component {
public:
    YQLORA_TYPE(Perception, Component)

    std::string faction;
    float sightRange = kDefaultSightRange;
    float sightAngle = kDefaultSightAngle;
    // Глаза в осях узла.
    Vec3 eyeOffset = kDefaultEyeOffset;
    // Что закрывает обзор: стены на этих слоях.
    LayerMask sightMask = kAllLayers;
    // Сколько смотреть на цель прямо перед собой, чтобы её заметить.
    float noticeSeconds = kDefaultNoticeSeconds;
    float wallDamping = kDefaultWallDamping;
    float memorySeconds = kDefaultMemorySeconds;
    Attitude targetAttitude = Attitude::Hostile;
    std::string targetKey;
    std::string lastKnownKey;
    std::string heardKey;

    // Замеченные и видимые сейчас цели.
    std::vector<NodeRef> visibleTargets() const;
    bool canSee(NodeRef target) const;
    // Цель в памяти: видна сейчас или видна недавно.
    bool remembers(NodeRef target) const;
    // Где цель видели последний раз; нулевой вектор - её нет в памяти.
    Vec3 lastKnownPosition(NodeRef target) const;
    // Отношение к цели по фракциям (без фракции - нейтрально).
    Attitude attitudeTo(NodeRef target) const;
    // Забыть цель, как будто её не видели.
    void forget(NodeRef target);

    // Цель замечена (и с этого кадра в visibleTargets).
    Event<NodeRef> onSeen;
    // Замеченная цель пропала из виду; в памяти она остаётся.
    Event<NodeRef> onLost;
    // Услышан шум: где и кто его сделал (может быть пусто).
    Event<Vec3, NodeRef> onHeard;

protected:
    void onEnable() override;
    void onDisable() override;

private:
    friend class AiWorld;

    struct Memory {
        NodeRef node;
        Vec3 lastPosition{0.0f};
        double lastSeen = 0.0;
        // Как давно смотрит на цель, доля нужного, чтобы заметить: 1 - заметил.
        float noticing = 0.0f;
        bool visible = false;
        bool noticed = false;
    };

    const Memory* memoryOf(NodeRef target) const;

    std::vector<Memory> m_memory;
    float m_sinceUpdate = 0.0f;
};

} // namespace yqlora
