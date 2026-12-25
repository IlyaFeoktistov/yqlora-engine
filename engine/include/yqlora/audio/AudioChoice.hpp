#pragma once

#include "yqlora/core/Export.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace yqlora {

// Звук, который выбрал игрок (меню настроек): громкости шин поверх раздела
// Audio, наушники или колонки и звук мест. Скрипт задаёт их через audio().setBusVolume, владелец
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

    // Наушники (HRTF) или колонки (панорама); nullopt - как в проекте.
    const std::optional<bool>& chosenHeadphones() const
    {
        return m_headphones;
    }

    void setHeadphones(bool headphones);

    // Что действует: выбор игрока, а без него - projectBinaural.
    bool headphones(bool projectBinaural) const
    {
        return m_headphones.value_or(projectBinaural);
    }

    // Звук мест: отзвук по геометрии и обход препятствий (выключают на
    // слабых машинах); nullopt - как в проекте. Выключенное в проекте не
    // включается.
    const std::optional<bool>& chosenAcoustics() const
    {
        return m_acoustics;
    }

    void setAcoustics(bool acoustics);

    bool acoustics() const
    {
        return m_acoustics.value_or(true);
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
    std::optional<bool> m_headphones;
    std::optional<bool> m_acoustics;
    std::uint64_t m_revision = 0;
};

} // namespace yqlora
