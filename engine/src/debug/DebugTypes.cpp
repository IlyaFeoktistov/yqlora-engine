#include "yqlora/debug/DebugTypes.hpp"

#include "yqlora/debug/DebugDraw.hpp"
#include "yqlora/debug/DebugSettings.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"

namespace yqlora {

void registerDebugTypes(TypeRegistry& registry)
{
    registry.registerSystem<DebugDraw>();
    registry.registerSettings<DebugSettings>("debug").property(
        "statisticsInBuiltGame",
        &DebugSettings::statisticsInBuiltGame
    );
}

} // namespace yqlora
