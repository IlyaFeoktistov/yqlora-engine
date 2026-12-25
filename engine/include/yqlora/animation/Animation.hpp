#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Curve.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

inline constexpr std::string_view kAnimationFileExtension = ".yanim";

inline constexpr float kDefaultAnimationLength = 1.0f;
// Короче анимация не бывает: цикл нулевой длины крутился бы бесконечно за кадр.
inline constexpr float kMinAnimationLength = 0.01f;

// Что делает анимация в конце: None - останавливается и оставляет последние
// значения, Loop - начинается сначала, PingPong - играет назад до начала и снова вперёд.
enum class AnimationLoop : std::uint8_t {
    None,
    Loop,
    PingPong,
};

// Ключ дорожки: значение value в момент time. Тип value - keyValueType типа
// дорожки. Касательные как у CurveKey; наклоны у Free - по компоненте на
// число вектора или цвета (x, y, z, w), у float только x. Значения-ступеньки
// касательную не смотрят.
struct AnimationKey {
    float time = 0.0f;
    PropertyValue value;
    CurveTangent tangent = CurveTangent::Auto;
    Vec4 inSlope{0.0f};
    Vec4 outSlope{0.0f};

    bool operator==(const AnimationKey&) const = default;
};

// Дорожка: свойство property узла по пути node от корня проигрывателя
// (пусто - сам корень) или его компонента component ("Light3D", второй
// такой же - "Light3D#1"; пусто - свойство узла). type - тип свойства;
// с самим свойством он сверяется, когда анимация запускается: в ресурсе
// узлов и реестра нет. Ключи по возрастанию времени.
// Дорожка, которая не прочиталась (тип не анимируется, ключ не того типа),
// хранит себя как была в файле (unknownSource, JSON), пишется обратно без
// изменений и не играет.
struct AnimationTrack {
    std::string node;
    std::string component;
    std::string property;
    PropertyType type = PropertyType::Float;
    std::vector<AnimationKey> keys{};
    std::string unknownSource{};

    bool operator==(const AnimationTrack&) const = default;
};

// Вызов метода method без аргументов у компонента component узла node в момент time.
struct AnimationEvent {
    float time = 0.0f;
    std::string node;
    std::string component;
    std::string method;

    bool operator==(const AnimationEvent&) const = default;
};

// Ресурс анимации (.yanim): дорожки свойств и события во времени. О сцене не
// знает: дорожки называют узлы путями, а свойства именами.
struct AnimationData {
    static constexpr std::string_view kResourceKind = kinds::kAnimation;

    // Секунды.
    float length = kDefaultAnimationLength;
    AnimationLoop loop = AnimationLoop::None;
    std::vector<AnimationTrack> tracks;
    std::vector<AnimationEvent> events;

    bool operator==(const AnimationData&) const = default;
};

// Свойства этих типов анимируются. Списки, записи и ссылки на компоненты -
// нет: у них нет одного значения, которое меняется со временем.
YQLORA_API bool isAnimatable(PropertyType type);

// Значения этих типов идут между ключами кривой (float и векторы), остальные
// - ступенькой.
YQLORA_API bool isInterpolated(PropertyType type);

// Сколько чисел у значения типа, идущего по кривой: 1 у float, 2-4 у
// векторов, 0 у ступенек. Каждое число - своя кривая.
YQLORA_API int interpolatedComponents(PropertyType type);

// Числа значения по компонентам (x, y, z, w; у float только x, у
// ступенек нули) и значение типа type из них: кривые идут по каждому числу.
YQLORA_API Vec4 animatedComponents(const PropertyValue& value);
YQLORA_API PropertyValue animatedValue(PropertyType type, const Vec4& components);

// Тип значения ключа у дорожки типа trackType: как у свойства, только
// перечисление хранится именем значения (порядок значений в коде можно
// менять), а ссылка на узел - путём от корня проигрывателя (анимация
// подходит любой копии дерева). Обе - строкой.
YQLORA_API PropertyType keyValueType(PropertyType trackType);

// Ключи по возрастанию времени (ключи с одним временем - в прежнем порядке).
YQLORA_API void sortKeys(AnimationTrack& track);

// Длина не меньше kMinAnimationLength, ключи и события по возрастанию времени.
YQLORA_API AnimationData sanitized(AnimationData animation);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::AnimationLoop, "None", "Loop", "PingPong")
