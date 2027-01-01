#include "yqlora/physics/ClothLevels.hpp"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace yqlora {

namespace {

// Граница border со сдвигом от уровня: ткань за ней (farther) держится,
// пока не подойдёт ближе border * (1 - доля), а ткань перед ней - пока не
// отойдёт дальше border * (1 + доля).
bool beyond(float distance, float border, bool farther)
{
    const float shift = farther ? 1.0f - kClothDistanceHysteresis : 1.0f + kClothDistanceHysteresis;

    return distance > border * shift;
}

} // namespace

ClothLevel clothLevelAt(ClothLevel current, float distance, float simulateDistance, float reducedDistance)
{
    if (beyond(distance, reducedDistance, current == ClothLevel::Frozen)) {
        return ClothLevel::Frozen;
    }
    if (beyond(distance, simulateDistance, current != ClothLevel::Full)) {
        return ClothLevel::Reduced;
    }

    return ClothLevel::Full;
}

std::vector<bool> clothBudgetFreezes(std::span<const ClothDemand> demands, int budget)
{
    std::vector<std::size_t> order(demands.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::ranges::stable_sort(order, {}, [&](std::size_t index) {
        return demands[index].distance;
    });
    std::vector<bool> frozen(demands.size(), false);
    // Не влезла одна - замирают и все дальше неё, даже маленькие: иначе
    // дальняя мелочь шла бы, а ближняя ткань стояла.
    int used = 0;
    bool full = false;
    for (const std::size_t index : order) {
        full = full || used + demands[index].particles > budget;
        frozen[index] = full;
        used += full ? 0 : demands[index].particles;
    }

    return frozen;
}

bool insideViewCone(const Vec3& eye, const Vec3& forward, float fovDegrees, const Vec3& center, float radius)
{
    const Vec3 toCenter = center - eye;
    const float distance = glm::length(toCenter);
    if (distance <= radius) {
        return true;
    }
    // Полуугол конуса - до угла кадра самого широкого экрана.
    const float halfHeight = std::tan(glm::radians(fovDegrees) * 0.5f);
    const float halfCone = std::atan(halfHeight * std::sqrt(1.0f + kWidestScreenAspect * kWidestScreenAspect));
    const float angle = std::acos(std::clamp(glm::dot(toCenter / distance, forward), -1.0f, 1.0f));
    const float reach = std::asin(std::min(radius / distance, 1.0f));

    return angle <= halfCone + reach;
}

} // namespace yqlora
