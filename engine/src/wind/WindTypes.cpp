#include "yqlora/wind/WindTypes.hpp"

#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/wind/WindSystem.hpp"
#include "yqlora/wind/WindZone.hpp"

#include <string>

namespace yqlora {

void registerWindTypes(TypeRegistry& registry)
{
    registry.registerSystem<WindSystem>();

    registry.registerComponent<WindZone>()
        .category(std::string(categories::kEffects))
        .guide(std::string(guides::kWind))
        .requiresNode<Node3D>()
        .property("shape", &WindZone::shape)
        .property("speed", &WindZone::speed)
        .property("radial", &WindZone::radial)
        .property("turbulence", &WindZone::turbulence)
        .range(0.0f, 1.0f)
        .property("turbulenceScale", &WindZone::turbulenceScale)
        .min(kMinWindNoiseScale)
        .property("gustStrength", &WindZone::gustStrength)
        .min(0.0f)
        .property("gustFrequency", &WindZone::gustFrequency)
        .min(0.0f)
        .property("gustScale", &WindZone::gustScale)
        .min(kMinWindNoiseScale)
        .property("seed", &WindZone::seed, &WindZone::setSeed)
        .method("velocityAt", &WindZone::velocityAt, {{"point"}, {"time"}});
}

} // namespace yqlora
