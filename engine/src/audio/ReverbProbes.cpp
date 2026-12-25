#include "yqlora/audio/ReverbProbes.hpp"

#include "yqlora/audio/AudioWorld.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/ZoneShape.hpp"

#include <glm/gtc/matrix_transform.hpp>

namespace yqlora {

namespace {

ZoneShape boxOf(const ReverbProbes& probes)
{
    return {.type = ZoneShapeType::Box, .size = probes.size, .blendDistance = 0.0f};
}

} // namespace

Mat4 ReverbProbes::volume() const
{
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!node) {
        return Mat4(1.0f);
    }
    // Единичный куб 0..1 - в коробку с центром в узле.
    const Mat4 box = glm::scale(glm::translate(Mat4(1.0f), -size * 0.5f), size);

    return node->worldMatrix() * box;
}

bool ReverbProbes::contains(const Vec3& point) const
{
    const auto* node = dynamic_cast<const Node3D*>(owner());

    return node && zoneWeight(boxOf(*this), *node, point) >= 1.0f;
}

void ReverbProbes::onEnterScene()
{
    if (AudioWorld* world = audioWorldOf(*this)) {
        world->add(*this);
    }
}

void ReverbProbes::onExitScene()
{
    if (AudioWorld* world = audioWorldOf(*this)) {
        world->remove(*this);
    }
}

} // namespace yqlora
