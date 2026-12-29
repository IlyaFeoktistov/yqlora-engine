#include "yqlora/debug/DebugSettings.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"

namespace yqlora {

const DebugSettings& debugSettingsOf(const EngineServices& services)
{
    static const DebugSettings defaults;
    const Project* project = services.project();
    const SettingsSection* section = project ? project->settings().find(typeNameOf<DebugSettings>()) : nullptr;

    return section ? static_cast<const DebugSettings&>(*section) : defaults;
}

} // namespace yqlora
