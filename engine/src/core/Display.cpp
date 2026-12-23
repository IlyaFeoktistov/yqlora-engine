#include "yqlora/core/Display.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/project/Project.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Меньше окна игра не просит: и меню, и игра в нём не помещаются.
constexpr int kMinSide = 320;

} // namespace

const DisplaySettings& displaySettingsOf(const EngineServices& services)
{
    static const DisplaySettings defaults;
    const Project* project = services.project();
    const SettingsSection* section = project ? project->settings().find(typeNameOf<DisplaySettings>()) : nullptr;

    return section ? static_cast<const DisplaySettings&>(*section) : defaults;
}

Resolution Display::resolution(const DisplaySettings& project) const
{
    return m_resolution.value_or(Resolution{project.width, project.height});
}

WindowMode Display::windowMode(const DisplaySettings& project) const
{
    return m_windowMode.value_or(project.windowMode);
}

bool Display::vsync(bool project) const
{
    return m_vsync.value_or(project);
}

void Display::setResolution(const Resolution& resolution)
{
    m_resolution = Resolution{std::max(resolution.width, kMinSide), std::max(resolution.height, kMinSide)};
    ++m_revision;
}

void Display::setWindowMode(WindowMode mode)
{
    m_windowMode = mode;
    ++m_revision;
}

void Display::setVsync(bool vsync)
{
    m_vsync = vsync;
    ++m_revision;
}

void Display::reset()
{
    m_resolution.reset();
    m_windowMode.reset();
    m_vsync.reset();
    ++m_revision;
}

} // namespace yqlora
