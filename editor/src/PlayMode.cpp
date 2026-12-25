#include "yqlora/editor/PlayMode.hpp"

#include "yqlora/audio/AudioRuntime.hpp"
#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/core/PlayerChoices.hpp"
#include "yqlora/input/InputBindings.hpp"
#include "yqlora/input/InputContexts.hpp"
#include "yqlora/input/InputSettings.hpp"
#include "yqlora/platform/InputFeeder.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/scene/PrefabExpansion.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/SceneBranches.hpp"
#include "yqlora/scene/SceneRequests.hpp"
#include "yqlora/ui/UiInputSystem.hpp"

#include <cassert>

namespace yqlora::editor {

PlayMode::PlayMode() = default;

PlayMode::~PlayMode() = default;

bool PlayMode::start(const Scene& source, ResourceId file)
{
    if (playing()) {
        return false;
    }
    m_input = Input{};
    m_services = std::make_unique<EngineServices>(m_input, source.services());
    const Project* project = m_services->project();
    m_choicesFile = project ? project->directory() / Project::buildDirectoryName() / kUserSettingsFile
                            : std::filesystem::path();
    if (!m_choicesFile.empty()) {
        readPlayerChoices(*m_services, m_choicesFile);
    }
    m_choicesRevision = playerChoicesRevision(*m_services);
    auto copy = std::make_unique<Scene>(*m_services);
    copy->setPlaying(true);
    // Копия через формат файла: в ней те же ID узлов, и выделение остаётся на месте.
    std::unique_ptr<Node> level;
    if (const Node* root = source.root()) {
        const TypeRegistry& registry = m_services->registry();
        const PrefabSources sources = PrefabSources::of(*m_services);
        level = SceneBranches::read(registry, SceneBranches::write(registry, *root), BranchIds::FromFile, &sources);
        if (!level) {
            log::error("Cannot copy the scene for Play");
            m_services.reset();

            return false;
        }
    }
    SceneRequests* scenes = copy->system<SceneRequests>();
    assert(scenes && "PlayMode: SceneRequests is registered with the engine types");
    scenes->start(std::move(level), Ref<SceneFile>{file});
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
    m_services->audio().setPaused(false);
    m_services.reset();
    m_paused = false;
}

void PlayMode::setPaused(bool paused)
{
    m_paused = playing() && paused;
    // Сцену на паузе не двигают, и её звуки сами не замрут: стоит весь звук.
    if (m_services) {
        m_services->audio().setPaused(m_paused);
    }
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
        InputFeeder feeder(m_input);
        InputBindings& bindings = m_services->inputBindings();
        bindings.update(feeder);
        const InputSettings& settings = bindings.actions();
        // Действия окна посчитаны по привязкам редактора: у игры - свои,
        // с переназначением игрока.
        feeder.refreshActions(settings);
        m_services->inputContexts().apply(m_input, m_services->cursor(), settings);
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
        saveChoices();
    }
}

bool PlayMode::quitRequested() const
{
    const SceneRequests* scenes = m_scene ? m_scene->system<SceneRequests>() : nullptr;

    return scenes && scenes->quitRequested();
}

void PlayMode::saveChoices()
{
    const std::uint64_t revision = playerChoicesRevision(*m_services);
    if (revision != m_choicesRevision && !m_choicesFile.empty()) {
        m_choicesRevision = revision;
        writePlayerChoices(*m_services, m_choicesFile);
    }
}

} // namespace yqlora::editor
