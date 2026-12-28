#include "yqlora/splines/SplineScatter.hpp"

#include "yqlora/math/Random.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/splines/Spline.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

void SplineScatter::setPrefab(const Ref<Prefab>& prefab)
{
    m_prefab = prefab;
    rebuild();
}

void SplineScatter::setSpacing(float spacing)
{
    m_spacing = std::max(spacing, kMinScatterSpacing);
    rebuild();
}

void SplineScatter::setStartOffset(float offset)
{
    m_startOffset = std::max(offset, 0.0f);
    rebuild();
}

void SplineScatter::setAlignToCurve(bool align)
{
    m_alignToCurve = align;
    rebuild();
}

void SplineScatter::setRandomOffset(const Vec3& offset)
{
    m_randomOffset = glm::max(offset, Vec3(0.0f));
    rebuild();
}

void SplineScatter::setRandomYawDegrees(float degrees)
{
    m_randomYawDegrees = std::max(degrees, 0.0f);
    rebuild();
}

void SplineScatter::setSeed(int seed)
{
    m_seed = seed;
    rebuild();
}

void SplineScatter::onEnterScene()
{
    if (auto* spline = owner()->getComponent<Spline>()) {
        m_splineChanged = spline->onChanged.connect(*this, [this] {
            rebuild();
        });
    }
    rebuild();
}

void SplineScatter::onExitScene()
{
    m_splineChanged.disconnect();
    clear();
}

void SplineScatter::clear()
{
    Node* node = owner();
    Scene* scene = node ? node->scene() : nullptr;
    for (const NodeId id : m_instances) {
        Node* instance = scene ? scene->find(id) : nullptr;
        if (instance && instance->parent() == node) {
            node->removeChild(*instance);
        }
    }
    m_instances.clear();
}

void SplineScatter::rebuild()
{
    clear();
    auto* node = dynamic_cast<Node3D*>(owner());
    Scene* scene = node ? node->scene() : nullptr;
    const auto* spline = node ? node->getComponent<Spline>() : nullptr;
    if (!scene || !spline || m_prefab.id == 0 || spline->segmentCount() == 0) {
        return;
    }
    const float step = m_spacing;
    const float length = spline->length();
    const Mat4 toLocal = glm::inverse(node->worldMatrix());
    const Quat nodeRotation = poseOf(node->worldMatrix()).rotation;
    Random random(static_cast<std::uint64_t>(static_cast<std::uint32_t>(m_seed)));
    // Расстояние - по номеру, а не накоплением шага: на длинном сплайне
    // ошибки сложения не копятся.
    const int count = m_startOffset <= length ? static_cast<int>(std::floor((length - m_startOffset) / step)) + 1 : 0;
    for (int index = 0; index < count; ++index) {
        const float distance = m_startOffset + static_cast<float>(index) * step;
        const Pose frame = spline->frameAt(distance);
        const Vec3 jitter{
            random.range(-m_randomOffset.x, m_randomOffset.x),
            random.range(-m_randomOffset.y, m_randomOffset.y),
            random.range(-m_randomOffset.z, m_randomOffset.z),
        };
        const float yaw = glm::radians(random.range(-m_randomYawDegrees, m_randomYawDegrees));
        // Сдвиг вдоль кривой - вдоль касательной (рамка смотрит в -Z).
        const Vec3 world = frame.position + frame.rotation * Vec3(jitter.x, jitter.y, -jitter.z);
        const Quat facing = m_alignToCurve ? frame.rotation : nodeRotation;
        const Quat rotation = facing * glm::angleAxis(yaw, Vec3(0.0f, 1.0f, 0.0f));
        auto* instance = dynamic_cast<Node3D*>(scene->instantiate(m_prefab, *node));
        if (!instance) {
            return;
        }
        instance->setGenerated(true);
        instance->transform().setPosition(Vec3(toLocal * Vec4(world, 1.0f)));
        instance->transform().setRotation(glm::inverse(nodeRotation) * rotation);
        m_instances.push_back(instance->id());
    }
}

} // namespace yqlora
