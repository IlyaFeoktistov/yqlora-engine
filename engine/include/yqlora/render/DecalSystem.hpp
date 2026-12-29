#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/Layers.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace yqlora {

class DecalGridCache;
class Node3D;

inline constexpr int kDefaultMaxDecals = 256;
inline constexpr int kMaxDecalsLimit = 4096;
// Декаль сверх предела гаснет за это время, а не пропадает разом.
inline constexpr float kDecalLimitFadeSeconds = 0.3f;
// В конце жизни декаль гаснет за долю жизни, но не дольше этого.
inline constexpr float kDecalEndFadeShare = 0.25f;
inline constexpr float kDecalEndFadeSeconds = 1.0f;
// Новая декаль заменяет декали пула того же материала, чей центр ближе этой
// доли её стороны: очередь в одну точку не копит след на следе.
inline constexpr float kDefaultDecalReplaceShare = 0.5f;

// Декаль из пула; 0 - нет декали.
struct DecalHandle {
    std::uint64_t id = 0;

    bool operator==(const DecalHandle&) const = default;
};

// Что ещё можно задать декали из пула; по умолчанию - как у компонента Decal.
struct DecalSpawnOptions {
    // Поворот картинки вокруг нормали, градусы: разные следы пуль.
    float angleDegrees = 0.0f;
    // Декаль едет вместе с узлом (ящик, в который попали) и пропадает с ним.
    Node3D* attachTo = nullptr;
    float opacity = 1.0f;
    float angleFade = 0.3f;
    int priority = 0;
    LayerMask layers = kAllLayers;
    // Доля большей стороны картинки: декали пула того же материала с
    // центром ближе неё убираются, новая ложится вместо них. 0 - не
    // заменяет (кровь, которая копится).
    float replaceShare = kDefaultDecalReplaceShare;
};

// Недолгие декали без узлов (следы пуль, кровь, брызги): spawn ставит
// декаль в точку поверхности, она живёт заданное время и гаснет в конце.
// Их не больше maxDecals раздела Graphics: сверх него самые старые гаснут
// первыми. Время декалей идёт со временем игры (на паузе стоит).
// Компоненты Decal живут сами по себе; система ведёт только их fadeOut.
class YQLORA_API DecalSystem final : public SceneSystem {
public:
    YQLORA_TYPE(DecalSystem, SceneSystem)

    explicit DecalSystem(Scene& scene);
    ~DecalSystem() override;

    void update(float deltaSeconds) override;

    // Декаль материала material на поверхности в точке position с нормалью
    // normal (наружу, к тому, кто смотрит): картинка size.x x size.y, size.z
    // - на какую глубину она проникает. seconds - сколько живёт (0 - пока
    // её не уберут или не вытеснит предел). Пустая ручка - материала нет
    // или нормаль нулевая.
    DecalHandle spawn(
        Ref<MaterialAsset> material,
        const Vec3& position,
        const Vec3& normal,
        const Vec3& size,
        float seconds,
        const DecalSpawnOptions& options = {}
    );

    void remove(DecalHandle handle);
    // Декаль ещё есть (в том числе гаснет).
    bool alive(DecalHandle handle) const;
    // Все декали пула (новый раунд).
    void clear();
    std::size_t count() const;

    // Декаль пула на кадр: где она и насколько видна сейчас.
    struct Pooled {
        DecalHandle handle;
        Ref<MaterialAsset> material;
        // Коробка в осях узла attached (0 - в мире).
        Mat4 box{1.0f};
        NodeId attached = 0;
        float opacity = 1.0f;
        float angleFade = 0.0f;
        int priority = 0;
        LayerMask layers = kAllLayers;
        float age = 0.0f;
        float lifetime = 0.0f;
        // Гаснет из-за предела: секунд до конца (меньше 0 - не гаснет).
        float limitFade = -1.0f;
    };

    const std::vector<Pooled>& pooled() const
    {
        return m_pooled;
    }

    // Сетка декалей прошлого кадра (Extract берёт её, пока декали стоят).
    DecalGridCache& gridCache() const
    {
        return *m_grid;
    }

private:
    std::size_t limit() const;
    // Центр декали пула в мире сейчас; nullopt - её узла уже нет.
    std::optional<Vec3> centerOf(const Pooled& pooled) const;

    std::vector<Pooled> m_pooled;
    std::uint64_t m_nextId = 1;
    std::unique_ptr<DecalGridCache> m_grid;
};

// Видимость декали пула сейчас: opacity с угасанием в конце жизни и по
// пределу.
YQLORA_API float visibilityOf(const DecalSystem::Pooled& decal);

} // namespace yqlora
