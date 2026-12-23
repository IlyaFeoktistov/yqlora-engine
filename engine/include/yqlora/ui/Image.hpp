#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/ui/Control.hpp"

#include <cstdint>

namespace yqlora {

// Как картинка занимает прямоугольник элемента.
enum class ImageMode : std::uint8_t {
    // Растягивается на весь прямоугольник.
    Stretch,
    // Целиком помещается с сохранением пропорций, посередине.
    KeepAspect,
    // Из девяти частей по границам разреза текстуры: углы не растягиваются.
    NineSlice,
};

// Картинка, окрашенная цветом.
class YQLORA_API Image : public Control {
public:
    explicit Image(std::string name = "Image")
        : Control(std::move(name))
    {
        setPointerFilter(PointerFilter::Stop);
    }

    YQLORA_TYPE(Image, Control)

    // Пусто - белый прямоугольник цвета color.
    ResourceRef texture() const
    {
        return m_texture;
    }

    void setTexture(ResourceRef texture)
    {
        m_texture = texture;
    }

    // sRGB, умножается на цвет картинки; альфа - непрозрачность.
    const Vec4& color() const
    {
        return m_color;
    }

    void setColor(const Vec4& color)
    {
        m_color = color;
    }

    ImageMode mode() const
    {
        return m_mode;
    }

    void setMode(ImageMode mode)
    {
        m_mode = mode;
    }

    void draw(UiDrawList& list) const override;

private:
    ResourceRef m_texture;
    Vec4 m_color{1.0f};
    ImageMode m_mode = ImageMode::Stretch;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::ImageMode, "Stretch", "KeepAspect", "NineSlice")
