#include "yqlora/navigation/NavigationSettings.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/project/Project.hpp"

#include <algorithm>

namespace yqlora {

NavigationSettings::NavigationSettings()
{
    setAreas({});
}

void NavigationSettings::setAreas(std::vector<NavigationArea> areas)
{
    std::erase_if(areas, [](const NavigationArea& area) {
        return area.name == kWalkableAreaName;
    });
    // Walkable - первой; её цена и цвет сохраняются, если она была.
    NavigationArea walkable{.name = std::string(kWalkableAreaName)};
    if (const auto kept = std::ranges::find(m_areas, kWalkableAreaName, &NavigationArea::name); kept != m_areas.end()) {
        walkable = *kept;
    }
    areas.insert(areas.begin(), walkable);
    if (areas.size() > static_cast<std::size_t>(kMaxNavigationAreas)) {
        areas.resize(static_cast<std::size_t>(kMaxNavigationAreas));
    }
    for (NavigationArea& area : areas) {
        area.cost = std::max(area.cost, kMinNavigationAreaCost);
    }
    m_areas = std::move(areas);
}

int NavigationSettings::areaIndex(std::string_view name) const
{
    if (name.empty()) {
        return 0;
    }
    const auto found = std::ranges::find(m_areas, name, &NavigationArea::name);

    return found == m_areas.end() ? -1 : static_cast<int>(found - m_areas.begin());
}

const NavigationSettings& navigationSettingsOf(const EngineServices& services)
{
    static const NavigationSettings defaults;
    const Project* project = services.project();
    const SettingsSection* section = project ? project->settings().find(typeNameOf<NavigationSettings>()) : nullptr;

    return section ? static_cast<const NavigationSettings&>(*section) : defaults;
}

} // namespace yqlora
