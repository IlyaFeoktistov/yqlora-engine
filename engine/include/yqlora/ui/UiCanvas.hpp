#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Node.hpp"

#include <cstdint>

namespace yqlora {

// Как холст переводит свои единицы в пиксели экрана.
enum class CanvasScale : std::uint8_t {
    // Интерфейс сделан под referenceResolution и масштабируется к экрану:
    // на любом экране он занимает ту же долю.
    ReferenceResolution,
    // Единица холста - pixelScale пикселей при любом размере экрана.
    ConstantPixelSize,
};

// По какой стороне экрана холст с ReferenceResolution берёт масштаб.
enum class CanvasMatch : std::uint8_t {
    Width,
    Height,
    // Меньший из масштабов по ширине и по высоте: эталонный прямоугольник
    // целиком помещается на экран.
    Smaller,
};

// Разрешение, под которое по умолчанию делают интерфейс.
inline constexpr Vec2 kDefaultReferenceResolution{1920.0f, 1080.0f};

// Корень интерфейса игрока: элементы (Control) под ним рисуются поверх
// игры, холсты - по возрастанию order. Холст может стоять где угодно в
// дереве (префаб врага держит свой интерфейс), холст под холстом
// раскладывается сам по себе на весь экран.
class YQLORA_API UiCanvas : public Node {
public:
    explicit UiCanvas(std::string name = "UiCanvas");

    YQLORA_TYPE(UiCanvas, Node)

    int order() const
    {
        return m_order;
    }

    void setOrder(int order);

    CanvasScale scaleMode() const
    {
        return m_scaleMode;
    }

    void setScaleMode(CanvasScale mode);

    const Vec2& referenceResolution() const
    {
        return m_referenceResolution;
    }

    void setReferenceResolution(const Vec2& resolution);

    CanvasMatch match() const
    {
        return m_match;
    }

    void setMatch(CanvasMatch match);

    float pixelScale() const
    {
        return m_pixelScale;
    }

    void setPixelScale(float scale);

    // Тема элементов холста; пусто - как у холста выше, а без него - тема
    // по умолчанию.
    ResourceRef theme() const
    {
        return m_theme;
    }

    void setTheme(ResourceRef theme)
    {
        m_theme = theme;
        invalidateLayout();
    }

    // Пикселей экрана в единице холста и размер холста в его единицах,
    // после последней раскладки.
    float scaleFactor() const
    {
        return m_scaleFactor;
    }

    const Vec2& size() const
    {
        return m_size;
    }

protected:
    void onEnterScene() override;
    void onExitScene() override;

private:
    friend class UiSystem;

    void invalidateLayout();

    int m_order = 0;
    CanvasScale m_scaleMode = CanvasScale::ReferenceResolution;
    Vec2 m_referenceResolution = kDefaultReferenceResolution;
    CanvasMatch m_match = CanvasMatch::Smaller;
    float m_pixelScale = 1.0f;
    ResourceRef m_theme{};
    float m_scaleFactor = 1.0f;
    Vec2 m_size{0.0f};
};

// Из единиц холста в пиксели экрана после последней раскладки: масштаб
// scaleFactor.
YQLORA_API Mat3 canvasTransform(const UiCanvas& canvas);

// Масштаб холста canvas на экране размера screen (пикселей в единице).
YQLORA_API float canvasScaleFactor(const UiCanvas& canvas, const Vec2& screen);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::CanvasScale, "ReferenceResolution", "ConstantPixelSize")
YQLORA_ENUM_NAMES(yqlora::CanvasMatch, "Width", "Height", "Smaller")
