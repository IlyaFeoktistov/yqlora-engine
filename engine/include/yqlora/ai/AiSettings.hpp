#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/project/SettingsSection.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

class EngineServices;

// Как одна фракция относится к другой.
enum class Attitude : std::uint8_t {
    Hostile,
    Neutral,
    Friendly,
};

// Отношение двух фракций. Пара без порядка: волки к деревне - то же, что
// деревня к волкам.
struct FactionAttitude {
    std::string first;
    std::string second;
    Attitude attitude = Attitude::Hostile;

    bool operator==(const FactionAttitude&) const = default;
};

// Раздел AI настроек проекта: фракции и отношения между ними. Своя
// фракция дружественна себе, разные - нейтральны, пока таблица attitudes
// не скажет иначе. Без фракции (пустое имя) - нейтрален ко всем.
class YQLORA_API AiSettings final : public SettingsSection {
public:
    YQLORA_TYPE(AiSettings, SettingsSection)

    std::vector<std::string> factions;
    std::vector<FactionAttitude> attitudes;

    Attitude attitude(std::string_view from, std::string_view to) const;
    // Отношение пары: строка таблицы меняется, добавляется или, если
    // отношение то же, что без неё, убирается.
    void setAttitude(std::string_view first, std::string_view second, Attitude attitude);
};

YQLORA_API const AiSettings& aiSettingsOf(const EngineServices& services);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::Attitude, "Hostile", "Neutral", "Friendly")

YQLORA_RECORD(
    yqlora::FactionAttitude,
    field("first", &yqlora::FactionAttitude::first, PropertyHint::FactionName),
    field("second", &yqlora::FactionAttitude::second, PropertyHint::FactionName),
    field("attitude", &yqlora::FactionAttitude::attitude)
)
