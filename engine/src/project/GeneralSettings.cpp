#include "yqlora/project/GeneralSettings.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/project/Project.hpp"

namespace yqlora {

const GeneralSettings& generalSettingsOf(const EngineServices& services)
{
    static const GeneralSettings defaults;
    const Project* project = services.project();
    const SettingsSection* section = project ? project->settings().find(typeNameOf<GeneralSettings>()) : nullptr;

    return section ? static_cast<const GeneralSettings&>(*section) : defaults;
}

} // namespace yqlora
