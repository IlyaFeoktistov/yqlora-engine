#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"

#include <cstdint>
#include <optional>

namespace yqlora {

class GraphicsSettings;

// Качество теней, которое выбирает игрок: High - раздел Graphics проекта как
// есть, ниже - его карты, каскады и отсчёты меньше, Ultra - больше.
enum class ShadowQuality : std::uint8_t {
    Low,
    Medium,
    High,
    Ultra,
};

// Графика игры: что выбрал игрок поверх раздела Graphics проекта. Скрипт меню
// настроек читает и задаёт значения здесь (Script::graphics()); кадр берёт
// их в Extract, владелец окна хранит выбор в папке данных пользователя,
// когда revision меняется. Как Display для экрана.
class YQLORA_API GraphicsChoice {
public:
    // Что сейчас действует: выбор игрока, а без него - проект.
    bool shadows(const GraphicsSettings& project) const;
    ShadowQuality shadowQuality() const;
    float renderScale(const GraphicsSettings& project) const;
    float sharpness(const GraphicsSettings& project) const;

    void setShadows(bool shadows);
    void setShadowQuality(ShadowQuality quality);
    // Обрезается до kMinRenderScale..kMaxRenderScale.
    void setRenderScale(float scale);
    // Обрезается до 0..1.
    void setSharpness(float sharpness);

    // Забыть выбор игрока: снова как в проекте.
    void reset();

    // Растёт с каждым изменением выбора игрока.
    std::uint64_t revision() const
    {
        return m_revision;
    }

    // Что выбрал игрок; nullopt - как в проекте.
    const std::optional<bool>& chosenShadows() const
    {
        return m_shadows;
    }

    const std::optional<ShadowQuality>& chosenShadowQuality() const
    {
        return m_shadowQuality;
    }

    const std::optional<float>& chosenRenderScale() const
    {
        return m_renderScale;
    }

    const std::optional<float>& chosenSharpness() const
    {
        return m_sharpness;
    }

private:
    std::optional<bool> m_shadows;
    std::optional<ShadowQuality> m_shadowQuality;
    std::optional<float> m_renderScale;
    std::optional<float> m_sharpness;
    std::uint64_t m_revision = 0;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::ShadowQuality, "Low", "Medium", "High", "Ultra")
