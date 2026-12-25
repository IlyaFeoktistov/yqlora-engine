#include "yqlora/audio/AcousticProbes.hpp"

#include "yqlora/audio/AudioWorld.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/ZoneShape.hpp"

#include <glm/common.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace yqlora {

namespace {

ZoneShape boxOf(const AcousticProbes& probes)
{
    return {.type = ZoneShapeType::Box, .size = probes.size, .blendDistance = 0.0f};
}

} // namespace

Mat4 AcousticProbes::volume() const
{
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!node) {
        return Mat4(1.0f);
    }
    // Steam Audio ставит пробы от угла коробки: сужение на шаг по полу
    // ставит их посреди клеток, а не на стены и стыки коробок уровня, где
    // луч вдоль общей грани двух коробок проскальзывает сквозь стену.
    const Vec3 grid = glm::max(size - Vec3(spacing, 0.0f, spacing), Vec3(0.0f));

    return node->worldMatrix() * glm::scale(Mat4(1.0f), grid);
}

bool AcousticProbes::contains(const Vec3& point) const
{
    const auto* node = dynamic_cast<const Node3D*>(owner());

    return node && zoneWeight(boxOf(*this), *node, point) >= 1.0f;
}

void AcousticProbes::onEnterScene()
{
    if (AudioWorld* world = audioWorldOf(*this)) {
        world->add(*this);
    }
}

void AcousticProbes::onExitScene()
{
    if (AudioWorld* world = audioWorldOf(*this)) {
        world->remove(*this);
    }
}

} // namespace yqlora
