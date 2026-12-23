#include "yqlora/editor/PlayMode.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/input/InputContexts.hpp"
#include "yqlora/input/InputSettings.hpp"
#include "yqlora/platform/InputFeeder.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/SceneSerializer.hpp"
#include "yqlora/ui/UiInputSystem.hpp"

namespace yqlora::editor {

PlayMode::PlayMode(const SceneSerializer& serializer)
    : m_serializer(serializer)
{
}

PlayMode::~PlayMode() = default;

bool PlayMode::start(const Scene& source)
{
    if (playing()) {
        return false;
    }
    m_input = Input{};
    m_services = std::make_unique<EngineServices>(m_input, source.services());
    // Копия через формат файла: в ней те же ID узлов, и выделение остаётся на месте.
    auto copy = std::make_unique<Scene>(*m_services);
    copy->setPlaying(true);
    if (!m_serializer.fromJson(*copy, m_serializer.toJson(source))) {
        log::error("Cannot copy the scene for Play");
        m_services.reset();

        return false;
    }
    m_scene = std::move(copy);
    m_paused = false;
    m_cursorReleased = false;

    return true;
}

void PlayMode::stop()
{
    if (!m_scene) {
        return;
    }
    m_scene->stop();
    m_scene.reset();
    m_services.reset();
    m_paused = false;
}

void PlayMode::setPaused(bool paused)
{
    m_paused = playing() && paused;
}

void PlayMode::setInputFocused(bool focused)
{
    if (focused && !m_inputFocused) {
        m_cursorReleased = false;
    }
    m_inputFocused = focused;
}

CursorMode PlayMode::windowCursor() const
{
    if (!playing() || !m_inputFocused || m_cursorReleased) {
        return CursorMode::Visible;
    }

    return m_services->cursor().mode();
}

bool PlayMode::wantsTextInput() const
{
    if (!playing() || !m_inputFocused) {
        return false;
    }
    const UiInputSystem* ui = m_scene->system<UiInputSystem>();

    return ui && ui->wantsTextInput();
}

void PlayMode::update(float deltaSeconds, const Input& input)
{
    m_input = m_inputFocused ? input : Input{};
    // Ввод копируется каждый кадр, поэтому стек копии глушит его заново.
    if (playing()) {
        const InputSettings& settings = inputSettingsOf(*m_services);
        m_services->inputContexts().apply(m_input, m_services->cursor(), settings);
        InputFeeder feeder(m_input);
        std::optional<Vec2> pointer;
        if (m_view) {
            const Vec2 local = m_input.mousePosition() - m_view->origin;
            feeder.setMousePosition(local);
            const bool inside = local.x >= 0.0f && local.y >= 0.0f && local.x < m_view->size.x
                                && local.y < m_view->size.y;
            if (m_inputFocused && inside) {
                pointer = local * m_view->pixelScale;
            }
        }
        if (running()) {
            if (UiInputSystem* ui = m_scene->system<UiInputSystem>()) {
                ui->handleInput(feeder, settings, pointer);
            }
        }
    }
    // Escape в игре отпускает курсор и редактору: игра видит Escape тоже и
    // может открыть по нему своё меню паузы.
    if (windowCursor() != CursorMode::Visible && m_input.wasKeyPressed(Key::Escape)) {
        m_cursorReleased = true;
    }
    if (running()) {
        m_scene->advance(deltaSeconds);
    }
    if (playing()) {
        // На паузе узлы тоже двигают: в инспекторе и манипулятором.
        m_scene->updateTransforms();
    }
}

} // namespace yqlora::editor
