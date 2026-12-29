#include "yqlora/render/DecalSystem.hpp"

#include "yqlora/math/Pose.hpp"
#include "yqlora/render/Decal.hpp"
#include "yqlora/render/DecalGrid.hpp"
#include "yqlora/render/GraphicsSettings.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

float visibilityOf(const DecalSystem::Pooled& decal)
{
    float result = decal.opacity;
    if (decal.lifetime > 0.0f) {
        const float fade = std::min(decal.lifetime * kDecalEndFadeShare, kDecalEndFadeSeconds);
        result *= std::clamp((decal.lifetime - decal.age) / fade, 0.0f, 1.0f);
    }
    if (decal.limitFade >= 0.0f) {
        result *= std::clamp(decal.limitFade / kDecalLimitFadeSeconds, 0.0f, 1.0f);
    }

    return result;
}

DecalSystem::DecalSystem(Scene& scene)
    : SceneSystem(scene)
    , m_grid(std::make_unique<DecalGridCache>())
{
}

DecalSystem::~DecalSystem() = default;

std::size_t DecalSystem::limit() const
{
    return static_cast<std::size_t>(std::clamp(graphicsSettingsOf(scene().services()).maxDecals, 0, kMaxDecalsLimit));
}

DecalHandle DecalSystem::spawn(
    Ref<MaterialAsset> material,
    const Vec3& position,
    const Vec3& normal,
    const Vec3& size,
    float seconds,
    const DecalSpawnOptions& options
)
{
    // Декаль проецирует вдоль своей -Z: внутрь поверхности, против нормали.
    const std::optional<Quat> facing = lookRotation(-normal);
    if (material.id == 0 || !facing) {
        return {};
    }
    const Quat spin = glm::angleAxis(glm::radians(options.angleDegrees), Vec3(0.0f, 0.0f, 1.0f));
    const Mat4 world = glm::translate(Mat4(1.0f), position) * glm::mat4_cast(*facing * spin)
                       * glm::scale(Mat4(1.0f), glm::max(size, Vec3(kMinDecalSize)));
    if (options.replaceShare > 0.0f) {
        const float reach = options.replaceShare * std::max(size.x, size.y);
        std::erase_if(m_pooled, [&](const Pooled& pooled) {
            const std::optional<Vec3> center = centerOf(pooled);

            return pooled.material.id == material.id && center && glm::distance(*center, position) < reach;
        });
    }
    Pooled decal{
        .handle = {m_nextId++},
        .material = material,
        .box = options.attachTo ? glm::inverse(options.attachTo->worldMatrix()) * world : world,
        .attached = options.attachTo ? options.attachTo->id() : 0,
        .opacity = std::clamp(options.opacity, 0.0f, 1.0f),
        .angleFade = std::clamp(options.angleFade, 0.0f, 1.0f),
        .priority = options.priority,
        .layers = options.layers,
        .lifetime = std::max(seconds, 0.0f),
    };
    m_pooled.push_back(decal);
    // Сверх предела самые старые из тех, что ещё не гаснут, начинают гаснуть.
    std::size_t lasting = static_cast<std::size_t>(std::ranges::count_if(m_pooled, [](const Pooled& pooled) {
        return pooled.limitFade < 0.0f;
    }));
    for (Pooled& pooled : m_pooled) {
        if (lasting <= limit()) {
            break;
        }
        if (pooled.limitFade < 0.0f) {
            pooled.limitFade = kDecalLimitFadeSeconds;
            --lasting;
        }
    }

    return decal.handle;
}

std::optional<Vec3> DecalSystem::centerOf(const Pooled& pooled) const
{
    if (pooled.attached == 0) {
        return Vec3(pooled.box[3]);
    }
    const auto* node = dynamic_cast<const Node3D*>(scene().find(pooled.attached));
    if (!node) {
        return std::nullopt;
    }

    return Vec3(node->worldMatrix() * pooled.box[3]);
}

void DecalSystem::remove(DecalHandle handle)
{
    std::erase_if(m_pooled, [&](const Pooled& pooled) {
        return pooled.handle == handle;
    });
}

bool DecalSystem::alive(DecalHandle handle) const
{
    return handle.id != 0 && std::ranges::any_of(m_pooled, [&](const Pooled& pooled) {
               return pooled.handle == handle;
           });
}

void DecalSystem::clear()
{
    m_pooled.clear();
}

std::size_t DecalSystem::count() const
{
    return m_pooled.size();
}

void DecalSystem::update(float deltaSeconds)
{
    for (Pooled& pooled : m_pooled) {
        pooled.age += deltaSeconds;
        if (pooled.limitFade >= 0.0f) {
            pooled.limitFade = std::max(pooled.limitFade - deltaSeconds, 0.0f);
        }
    }
    std::erase_if(m_pooled, [&](const Pooled& pooled) {
        const bool expired = pooled.lifetime > 0.0f && pooled.age >= pooled.lifetime;
        const bool squeezed = pooled.limitFade == 0.0f;
        // Узел, к которому декаль привязана, пропал - пропадает и она.
        const bool orphaned = pooled.attached != 0 && !dynamic_cast<const Node3D*>(scene().find(pooled.attached));

        return expired || squeezed || orphaned;
    });
    if (const RenderSystem* render = scene().system<RenderSystem>()) {
        // Копия: погасшая декаль выключается, а список может от этого меняться.
        const std::vector<Decal*> decals = render->decals();
        for (Decal* decal : decals) {
            decal->advanceFade(deltaSeconds);
        }
    }
}

void Decal::fadeOut(float seconds)
{
    m_fadeSeconds = std::max(seconds, 0.0f);
    m_fadeLeft = m_fadeSeconds;
    if (m_fadeSeconds == 0.0f) {
        m_fadeLeft = -1.0f;
        setEnabled(false);
    }
}

float Decal::fadeFactor() const
{
    return m_fadeLeft < 0.0f ? 1.0f : m_fadeLeft / m_fadeSeconds;
}

void Decal::advanceFade(float deltaSeconds)
{
    if (m_fadeLeft < 0.0f) {
        return;
    }
    m_fadeLeft -= deltaSeconds;
    if (m_fadeLeft <= 0.0f) {
        m_fadeLeft = -1.0f;
        setEnabled(false);
    }
}

} // namespace yqlora
