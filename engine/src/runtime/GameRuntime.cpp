#include "yqlora/runtime/GameRuntime.hpp"

#include "yqlora/debug/StatsOverlay.hpp"

#include "yqlora/debug/DebugDraw.hpp"
#include "yqlora/render/FrameBuilder.hpp"
#include "yqlora/render/FrameExtract.hpp"
#include "yqlora/ui/UiInputSystem.hpp"
#include "yqlora/ui/UiSystem.hpp"

namespace yqlora {

GameRuntime::GameRuntime(const EngineServices& services)
    : m_scene(services)
{
    m_scene.setPlaying(true);
}

void GameRuntime::setScreenSize(const Vec2& size)
{
    if (UiSystem* ui = m_scene.system<UiSystem>()) {
        ui->setScreenSize(size);
    }
}

void GameRuntime::handleUiInput(InputFeeder& input, const InputSettings& settings, const Vec2& pointer)
{
    if (UiInputSystem* ui = m_scene.system<UiInputSystem>()) {
        ui->handleInput(input, settings, pointer);
    }
}

bool GameRuntime::wantsTextInput() const
{
    const UiInputSystem* ui = m_scene.system<UiInputSystem>();

    return ui && ui->wantsTextInput();
}

void GameRuntime::simulate(float deltaSeconds)
{
    m_scene.advance(deltaSeconds);
}

void GameRuntime::updateTransforms()
{
    m_scene.updateTransforms();
}

FrameData GameRuntime::extract(float aspect)
{
    FrameData frame = extractFrame(m_scene, aspect);
    if (const DebugDraw* debug = m_scene.system<DebugDraw>()) {
        const DebugChannels channels = debug->gameChannels();
        const Vec3 viewer = frame.views.empty() ? Vec3(0.0f) : frame.views.front().camera.position;
        extractDebugLines(m_scene, {channels, viewer}, frame);
    }
    extractUi(m_scene, frame);
    extractStats(m_scene, frame);

    return frame;
}

} // namespace yqlora
