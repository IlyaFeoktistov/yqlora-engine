#include "yqlora/render/GraphicsChoice.hpp"

#include "yqlora/render/GraphicsSettings.hpp"

#include <algorithm>

namespace yqlora {

bool GraphicsChoice::shadows(const GraphicsSettings& project) const
{
    return m_shadows.value_or(project.shadows);
}

ShadowQuality GraphicsChoice::shadowQuality() const
{
    return m_shadowQuality.value_or(ShadowQuality::High);
}

float GraphicsChoice::renderScale(const GraphicsSettings& project) const
{
    return std::clamp(m_renderScale.value_or(project.renderScale), kMinRenderScale, kMaxRenderScale);
}

float GraphicsChoice::sharpness(const GraphicsSettings& project) const
{
    return std::clamp(m_sharpness.value_or(project.sharpness), 0.0f, 1.0f);
}

void GraphicsChoice::setShadows(bool shadows)
{
    m_shadows = shadows;
    ++m_revision;
}

void GraphicsChoice::setShadowQuality(ShadowQuality quality)
{
    m_shadowQuality = quality;
    ++m_revision;
}

void GraphicsChoice::setRenderScale(float scale)
{
    m_renderScale = std::clamp(scale, kMinRenderScale, kMaxRenderScale);
    ++m_revision;
}

void GraphicsChoice::setSharpness(float sharpness)
{
    m_sharpness = std::clamp(sharpness, 0.0f, 1.0f);
    ++m_revision;
}

void GraphicsChoice::reset()
{
    m_shadows.reset();
    m_shadowQuality.reset();
    m_renderScale.reset();
    m_sharpness.reset();
    ++m_revision;
}

} // namespace yqlora
