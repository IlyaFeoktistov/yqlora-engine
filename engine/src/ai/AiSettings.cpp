#include "yqlora/ai/AiSettings.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/project/Project.hpp"

namespace yqlora {

Attitude AiSettings::attitude(std::string_view from, std::string_view to) const
{
    if (from.empty() || to.empty()) {
        return Attitude::Neutral;
    }
    for (const FactionAttitude& entry : attitudes) {
        if ((entry.first == from && entry.second == to) || (entry.first == to && entry.second == from)) {
            return entry.attitude;
        }
    }

    return from == to ? Attitude::Friendly : Attitude::Neutral;
}

const AiSettings& aiSettingsOf(const EngineServices& services)
{
    static const AiSettings defaults;
    const Project* project = services.project();
    const SettingsSection* section = project ? project->settings().find(typeNameOf<AiSettings>()) : nullptr;

    return section ? static_cast<const AiSettings&>(*section) : defaults;
}

} // namespace yqlora
