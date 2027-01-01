#include "yqlora/physics/SoftBodyPlan.hpp"

#include "yqlora/physics/Cloth.hpp"
#include "yqlora/physics/Rope.hpp"

#include <cmath>
#include <limits>

namespace yqlora {

namespace {

constexpr float kSoftestCompliance = 1.0e-2f;
constexpr float kStiffestCompliance = 1.0e-7f;
constexpr float kLraSlack = 0.01f;
constexpr float kSoftestLraStretch = 1.0f;

} // namespace

float softCompliance(float stiffness)
{
    if (stiffness >= 1.0f) {
        return 0.0f;
    }

    return kSoftestCompliance * std::pow(kStiffestCompliance / kSoftestCompliance, stiffness);
}

float optionalSoftCompliance(float stiffness)
{
    return stiffness > 0.0f ? softCompliance(stiffness) : std::numeric_limits<float>::max();
}

float softLraMultiplier(float stretchStiffness)
{
    return 1.0f + kLraSlack + (1.0f - stretchStiffness) * kSoftestLraStretch;
}

std::optional<SoftBodyPlan> planSoftBody(const SoftBody& body, ClothBindingCache& bindings)
{
    if (const auto* cloth = dynamic_cast<const Cloth*>(&body)) {
        return planCloth(*cloth, bindings);
    }
    if (const auto* rope = dynamic_cast<const Rope*>(&body)) {
        return planRope(*rope);
    }

    return std::nullopt;
}

std::vector<SoftSource> softSourcesOf(const SoftBody& body)
{
    const auto* cloth = dynamic_cast<const Cloth*>(&body);

    return cloth ? clothSources(*cloth) : std::vector<SoftSource>{};
}

} // namespace yqlora
