#include "yqlora/ui/UiCanvas.hpp"

#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/UiSystem.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Эталон меньше пикселя и масштаб около нуля делали бы холст бесконечным.
constexpr float kMinReferenceSide = 1.0f;
constexpr float kMinPixelScale = 0.01f;

} // namespace

UiCanvas::UiCanvas(std::string name)
    : Node(std::move(name))
{
}

void UiCanvas::setOrder(int order)
{
    m_order = order;
    if (UiSystem* system = scene() ? scene()->system<UiSystem>() : nullptr) {
        system->sortCanvases();
    }
}

void UiCanvas::setScaleMode(CanvasScale mode)
{
    m_scaleMode = mode;
    invalidateLayout();
}

void UiCanvas::setReferenceResolution(const Vec2& resolution)
{
    m_referenceResolution = glm::max(resolution, Vec2(kMinReferenceSide));
    invalidateLayout();
}

void UiCanvas::setMatch(CanvasMatch match)
{
    m_match = match;
    invalidateLayout();
}

void UiCanvas::setPixelScale(float scale)
{
    m_pixelScale = std::max(scale, kMinPixelScale);
    invalidateLayout();
}

void UiCanvas::onEnterScene()
{
    if (UiSystem* system = scene()->system<UiSystem>()) {
        system->add(*this);
    }
}

void UiCanvas::onExitScene()
{
    if (UiSystem* system = scene()->system<UiSystem>()) {
        system->remove(*this);
    }
}

void UiCanvas::invalidateLayout()
{
    if (UiSystem* system = scene() ? scene()->system<UiSystem>() : nullptr) {
        system->invalidate();
    }
}

Mat3 canvasTransform(const UiCanvas& canvas)
{
    Mat3 transform(1.0f);
    transform[0][0] = canvas.scaleFactor();
    transform[1][1] = canvas.scaleFactor();

    return transform;
}

float canvasScaleFactor(const UiCanvas& canvas, const Vec2& screen)
{
    if (canvas.scaleMode() == CanvasScale::ConstantPixelSize) {
        return canvas.pixelScale();
    }
    const Vec2 scales = screen / canvas.referenceResolution();
    switch (canvas.match()) {
    case CanvasMatch::Width: return scales.x;
    case CanvasMatch::Height: return scales.y;
    case CanvasMatch::Smaller: break;
    }

    return std::min(scales.x, scales.y);
}

} // namespace yqlora
