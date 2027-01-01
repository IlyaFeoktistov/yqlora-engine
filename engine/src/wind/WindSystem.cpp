#include "yqlora/wind/WindSystem.hpp"

#include "yqlora/debug/DebugLines.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/wind/WindZone.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace yqlora {

namespace {

// Сетка стрелок поля: шаг, метры, и сколько шагов в каждую сторону от
// камеры по горизонтали.
constexpr float kFieldSpacing = 4.0f;
constexpr int kFieldReach = 6;
// Длина стрелки - путь воздуха за столько секунд.
constexpr float kFieldArrowSeconds = 0.5f;
constexpr DebugPen kFieldPen{.color = {0.55f, 0.85f, 1.0f, 1.0f}, .depthTest = true};

} // namespace

Vec3 WindSystem::velocityAt(const Vec3& position) const
{
    return velocityAt(position, static_cast<float>(scene().time().elapsed()));
}

Vec3 WindSystem::velocityAt(const Vec3& position, float time) const
{
    Vec3 velocity(0.0f);
    for (const WindZone* zone : m_zones) {
        if (zone->activeAndEnabled()) {
            velocity += zone->velocityAt(position, time);
        }
    }

    return velocity;
}

void WindSystem::drawDebug(DebugLines& lines, const DebugRequest& request)
{
    if (!request.channels.contains(kWindFieldDebugChannel) || m_zones.empty()) {
        return;
    }
    const float time = static_cast<float>(scene().time().elapsed());
    // Сетка привязана к миру, а не к камере: стрелки не ползут за ней.
    const Vec3 origin(
        std::round(request.viewer.x / kFieldSpacing) * kFieldSpacing,
        request.viewer.y,
        std::round(request.viewer.z / kFieldSpacing) * kFieldSpacing
    );
    for (int x = -kFieldReach; x <= kFieldReach; ++x) {
        for (int z = -kFieldReach; z <= kFieldReach; ++z) {
            const Vec3 point = origin + Vec3(static_cast<float>(x), 0.0f, static_cast<float>(z)) * kFieldSpacing;
            const Vec3 velocity = velocityAt(point, time);
            if (velocity != Vec3(0.0f)) {
                lines.arrow(point, point + velocity * kFieldArrowSeconds, kFieldPen);
            }
        }
    }
}

void WindSystem::addDebugChannels(DebugChannels& channels) const
{
    channels.emplace(kWindFieldDebugChannel);
}

void WindSystem::add(WindZone& zone)
{
    m_zones.push_back(&zone);
}

void WindSystem::remove(const WindZone& zone)
{
    std::erase(m_zones, &zone);
}

} // namespace yqlora
