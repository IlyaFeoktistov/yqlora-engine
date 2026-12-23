#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/ui/Control.hpp"

namespace yqlora {

// Цвет новой панели в sRGB: тёмный, чуть прозрачный фон поверх игры.
inline constexpr Vec4 kDefaultPanelColor{0.11f, 0.12f, 0.14f, 0.92f};

// Фон: текстура, окрашенная цветом, на весь прямоугольник. Текстура с
// границами разреза (настройки импорта) рисуется из девяти частей, поэтому
// углы не растягиваются. Новая панель - скруглённый встроенный фон.
class YQLORA_API Panel : public Control {
public:
    explicit Panel(std::string name = "Panel")
        : Control(std::move(name))
    {
        setPointerFilter(PointerFilter::Stop);
    }

    YQLORA_TYPE(Panel, Control)

    // sRGB, альфа - непрозрачность.
    const Vec4& color() const
    {
        return m_color;
    }

    void setColor(const Vec4& color)
    {
        m_color = color;
    }

    // Пусто - сплошной цвет без текстуры.
    ResourceRef texture() const
    {
        return m_texture;
    }

    void setTexture(ResourceRef texture)
    {
        m_texture = texture;
    }

    void draw(UiDrawList& list) const override;

private:
    Vec4 m_color = kDefaultPanelColor;
    ResourceRef m_texture{builtin::kUiRoundedTexture};
};

} // namespace yqlora
