#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/project/SettingsSection.hpp"
#include "yqlora/reflection/EnumNames.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace yqlora {

class EngineServices;

// Как окно игры занимает экран.
enum class WindowMode : std::uint8_t {
    Windowed,
    // Без рамки во весь экран, в разрешении рабочего стола: переключение
    // мгновенное, другие окна поверх показываются.
    Borderless,
    // Исключительный полноэкранный режим в разрешении игры.
    Fullscreen,
};

// Ширина и высота окна или экрана в пикселях.
struct Resolution {
    int width = 0;
    int height = 0;

    bool operator==(const Resolution&) const = default;
};

inline constexpr Resolution kDefaultResolution{1280, 720};

// Раздел Display настроек проекта: каким окно игры открывается, пока игрок
// не выбрал другое в меню настроек (Display). Редактор окно по нему не
// меняет: это настройки выпущенной игры и проигрывателя.
class YQLORA_API DisplaySettings final : public SettingsSection {
public:
    YQLORA_TYPE(DisplaySettings, SettingsSection)

    int width = kDefaultResolution.width;
    int height = kDefaultResolution.height;
    WindowMode windowMode = WindowMode::Windowed;
    // Окно в режиме Windowed можно тянуть за края.
    bool resizable = true;
};

// Раздел Display открытого проекта, а без проекта - значения по умолчанию.
YQLORA_API const DisplaySettings& displaySettingsOf(const EngineServices& services);

// Экран игры: что выбрал игрок поверх раздела Display проекта (и vsync поверх
// раздела Graphics). Скрипт меню настроек читает и задаёт значения здесь
// (Script::display()); владелец окна применяет их, когда revision меняется,
// и хранит выбор игрока в папке данных пользователя.
class YQLORA_API Display {
public:
    // Что сейчас действует: выбор игрока, а без него - проект.
    Resolution resolution(const DisplaySettings& project) const;
    WindowMode windowMode(const DisplaySettings& project) const;
    bool vsync(bool project) const;

    void setResolution(const Resolution& resolution);
    void setWindowMode(WindowMode mode);
    void setVsync(bool vsync);

    // Забыть выбор игрока: снова как в проекте.
    void reset();

    // Разрешения, которые показывает меню настроек; список ведёт владелец
    // окна по режимам экрана.
    const std::vector<Resolution>& resolutions() const
    {
        return m_resolutions;
    }

    void setResolutions(std::vector<Resolution> resolutions)
    {
        m_resolutions = std::move(resolutions);
    }

    // Растёт с каждым изменением выбора игрока.
    std::uint64_t revision() const
    {
        return m_revision;
    }

    // Что выбрал игрок; nullopt - как в проекте.
    const std::optional<Resolution>& chosenResolution() const
    {
        return m_resolution;
    }

    const std::optional<WindowMode>& chosenWindowMode() const
    {
        return m_windowMode;
    }

    const std::optional<bool>& chosenVsync() const
    {
        return m_vsync;
    }

private:
    std::optional<Resolution> m_resolution;
    std::optional<WindowMode> m_windowMode;
    std::optional<bool> m_vsync;
    std::vector<Resolution> m_resolutions;
    std::uint64_t m_revision = 0;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::WindowMode, "Windowed", "Borderless", "Fullscreen")
