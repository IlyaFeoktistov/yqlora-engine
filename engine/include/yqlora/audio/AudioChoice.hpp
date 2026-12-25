#pragma once

#include "yqlora/core/Export.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace yqlora {

// Громкости шин, которые выбрал игрок (меню настроек), поверх громкостей
// шин раздела Audio. Скрипт задаёт их через audio().setBusVolume, владелец
// окна хранит выбор в папке данных пользователя, когда revision меняется.
// Как GraphicsChoice для графики.
class YQLORA_API AudioChoice {
public:
    // Что выбрал игрок для шины bus; nullopt - как в проекте.
    std::optional<float> chosenVolume(std::string_view bus) const;

    // Обрезается до 0..1.
    void setVolume(std::string_view bus, float volume);

    const std::map<std::string, float, std::less<>>& chosenVolumes() const
    {
        return m_volumes;
    }

    // Забыть выбор игрока: снова как в проекте.
    void reset();

    // Растёт с каждым изменением выбора игрока.
    std::uint64_t revision() const
    {
        return m_revision;
    }

private:
    std::map<std::string, float, std::less<>> m_volumes;
    std::uint64_t m_revision = 0;
};

} // namespace yqlora
