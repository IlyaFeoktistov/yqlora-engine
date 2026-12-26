#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/project/SettingsSection.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

class EngineServices;

// Областей не больше, чем бит во флагах многоугольника Detour: область
// исключается у агента флагом.
inline constexpr int kMaxNavigationAreas = 16;
// Первая область, всегда есть: всё, что не помечено другой.
inline constexpr std::string_view kWalkableAreaName = "Walkable";
// Самая низкая цена области: дешевле - поиск пути перестаёт быть точным.
inline constexpr float kMinNavigationAreaCost = 0.1f;
// Цвет области Walkable на гизмо карты.
inline constexpr Vec4 kWalkableAreaColor{0.1f, 0.75f, 1.0f, 1.0f};

// Область карты навигации: часть поверхности со своей ценой прохода (дорога
// дешевле, болото дороже). Цвет - для гизмо карты.
struct NavigationArea {
    std::string name;
    float cost = 1.0f;
    Vec4 color = kWalkableAreaColor;

    bool operator==(const NavigationArea&) const = default;
};

// Раздел Navigation настроек проекта: области карты. Первая - Walkable.
class YQLORA_API NavigationSettings final : public SettingsSection {
public:
    YQLORA_TYPE(NavigationSettings, SettingsSection)

    NavigationSettings();

    const std::vector<NavigationArea>& areas() const
    {
        return m_areas;
    }

    // Первой всегда остаётся Walkable, лишние сверх kMaxNavigationAreas
    // отбрасываются, цена - не ниже kMinNavigationAreaCost.
    void setAreas(std::vector<NavigationArea> areas);

    // Номер области по имени; пусто - Walkable (0); неизвестная - -1.
    int areaIndex(std::string_view name) const;

private:
    std::vector<NavigationArea> m_areas;
};

YQLORA_API const NavigationSettings& navigationSettingsOf(const EngineServices& services);

} // namespace yqlora

YQLORA_RECORD(
    yqlora::NavigationArea,
    field("name", &yqlora::NavigationArea::name),
    field("cost", &yqlora::NavigationArea::cost).min(yqlora::kMinNavigationAreaCost),
    field("color", &yqlora::NavigationArea::color, yqlora::PropertyHint::Color)
)
