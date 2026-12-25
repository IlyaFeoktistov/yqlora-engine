#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/ZoneShape.hpp"

#include <vector>

namespace yqlora {

inline constexpr float kDefaultZoneDecay = 1.5f;
inline constexpr float kMinZoneDecay = 0.1f;
inline constexpr float kMaxZoneDecay = 20.0f;
inline constexpr float kDefaultZoneDamping = 0.5f;
inline constexpr float kDefaultZoneRoomSize = 10.0f;
inline constexpr float kMaxZoneRoomSize = 100.0f;
inline constexpr float kDefaultZoneLevel = 0.5f;
inline constexpr float kDefaultZoneEchoDelay = 0.3f;
inline constexpr float kMaxZoneEchoDelay = 5.0f;
inline constexpr float kDefaultZoneEchoFeedback = 0.4f;
// Больше - эхо не гаснет.
inline constexpr float kMaxZoneEchoFeedback = 0.95f;

// Звучание зоны отзвука поверх посчитанного по геометрии или вместо него.
struct ReverbPreset {
    // Сколько остаётся от отзвука, посчитанного по геометрии: 1 - зона
    // поверх него, 0 - вместо.
    float computed = 1.0f;
    // Громкость хвоста зоны, 0..1.
    float level = kDefaultZoneLevel;
    // За сколько секунд хвост на средних частотах гаснет на 60 дБ.
    float decay = kDefaultZoneDecay;
    // Насколько быстрее гаснут высокие, 0..1: 0 - как средние (кафель), 1 -
    // почти сразу (ковры, мебель).
    float damping = kDefaultZoneDamping;
    // Расстояние до стен, метры: хвост начинается, когда звук дошёл до них и
    // вернулся.
    float roomSize = kDefaultZoneRoomSize;
    // Эхо: громкость, задержка повтора в секундах и доля громкости каждого
    // следующего повтора (ущелье, колодец).
    float echoLevel = 0.0f;
    float echoDelay = kDefaultZoneEchoDelay;
    float echoFeedback = kDefaultZoneEchoFeedback;

    bool operator==(const ReverbPreset&) const = default;
};

// Без зон: только посчитанный отзвук.
inline constexpr ReverbPreset kNoReverbZone{.level = 0.0f};

// Зона отзвука на узле: в её форме звуки звучат по её ReverbPreset,
// снаружи - гаснут по краю формы. Зоны с большим priority ложатся поверх
// меньших, каждая по своему весу (weight на вес формы в точке слушателя).
class YQLORA_API ReverbZone final : public Component {
public:
    YQLORA_TYPE(ReverbZone, Component)

    ZoneShape shape;
    int priority = 0;
    // 0..1: игра плавно включает зону, меняя его.
    float weight = 1.0f;
    ReverbPreset preset;

protected:
    void onEnterScene() override;
    void onExitScene() override;
};

// Зона в точке слушателя для смешивания: её вес там (форма на weight) и звучание.
struct ReverbZoneSample {
    int priority = 0;
    float weight = 0.0f;
    ReverbPreset preset;
};

// Звучание зон в точке: от kNoReverbZone зоны ложатся по возрастанию
// priority. Громкости (computed, level, echoLevel) идут к зоне по её весу, а
// характер (decay, damping, roomSize, echoDelay, echoFeedback) - по её доле
// в весе уже легших зон: одна зона на половине веса звучит вдвое тише, но
// своим характером.
YQLORA_API ReverbPreset blendReverbZones(std::vector<ReverbZoneSample> zones);

} // namespace yqlora

YQLORA_RECORD(
    yqlora::ReverbPreset,
    field("computed", &yqlora::ReverbPreset::computed).range(0.0f, 1.0f),
    field("level", &yqlora::ReverbPreset::level, PropertyHint::Volume).range(0.0f, 1.0f),
    field("decay", &yqlora::ReverbPreset::decay).range(yqlora::kMinZoneDecay, yqlora::kMaxZoneDecay),
    field("damping", &yqlora::ReverbPreset::damping).range(0.0f, 1.0f),
    field("roomSize", &yqlora::ReverbPreset::roomSize).range(0.0f, yqlora::kMaxZoneRoomSize),
    field("echoLevel", &yqlora::ReverbPreset::echoLevel, PropertyHint::Volume).range(0.0f, 1.0f),
    field("echoDelay", &yqlora::ReverbPreset::echoDelay).range(0.0f, yqlora::kMaxZoneEchoDelay),
    field("echoFeedback", &yqlora::ReverbPreset::echoFeedback).range(0.0f, yqlora::kMaxZoneEchoFeedback)
)
