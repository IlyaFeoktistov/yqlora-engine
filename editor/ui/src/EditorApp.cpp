#include "yqlora/editor/ui/EditorApp.hpp"
#include "yqlora/debug/FrameStats.hpp"
#include "yqlora/debug/Profiler.hpp"

#include "yqlora/editor/ui/core/ActionIds.hpp"
#include "yqlora/editor/ui/core/DefaultLayout.hpp"
#include "yqlora/editor/ui/core/EditorActions.hpp"
#include "yqlora/editor/ui/menu/MainMenu.hpp"

#include "yqlora/editor/ui/panels/AnimationPanel.hpp"
#include "yqlora/editor/ui/panels/BehaviorTreePanel.hpp"
#include "yqlora/editor/ui/panels/EditorSettingsPanel.hpp"
#include "yqlora/editor/ui/panels/FileSystemPanel.hpp"
#include "yqlora/editor/ui/panels/FoliagePanel.hpp"
#include "yqlora/editor/ui/panels/GamePanel.hpp"
#include "yqlora/editor/ui/panels/InspectorPanel.hpp"
#include "yqlora/editor/ui/panels/ProfilerPanel.hpp"
#include "yqlora/editor/ui/panels/SceneTreePanel.hpp"
#include "yqlora/editor/ui/panels/TerrainPanel.hpp"
#include "yqlora/editor/ui/panels/ViewportPanel.hpp"
#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/core/AppPaths.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/debug/DebugDraw.hpp"
#include "yqlora/editor/ProjectArchive.hpp"
#include "yqlora/editor/ProjectSetup.hpp"
#include "yqlora/i18n/Language.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/platform/Platform.hpp"
#include "yqlora/scripting/ScriptsSettings.hpp"

#include <imgui.h>
// ImGuizmo.h использует типы ImGui и должен идти после imgui.h.
#include <ImGuizmo.h>

namespace yqlora::editor {

namespace {

// Из имени строится папка настроек редактора, поэтому латиница без пробелов.
constexpr const char* kApplicationName = "Editor";
constexpr const char* kTitleKey = "editor.title";
constexpr int kWindowWidth = 1600;
constexpr int kWindowHeight = 900;
constexpr const char* kThemeFile = "themes/dark.json";
constexpr const char* kProjectListFile = "projects.json";
constexpr const char* kEditorSettingsFile = "editor.json";

// Мышь или клавиатура не у интерфейса (EditorContext::mouseCaptured,
// keyboardCaptured): под скрытым курсором кнопки не подсвечиваются и не
// нажимаются, WASD не печатается в поля ввода.
void captureInterfaceInput(bool mouse, bool keyboard)
{
    constexpr ImGuiConfigFlags kMouse = ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange;
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags = mouse ? io.ConfigFlags | kMouse : io.ConfigFlags & ~kMouse;
    io.ConfigFlags = keyboard ? io.ConfigFlags | ImGuiConfigFlags_NoKeyboard
                              : io.ConfigFlags & ~ImGuiConfigFlags_NoKeyboard;
}

} // namespace

EditorApp::EditorApp()
    : Application({
          .name = kApplicationName,
          .titleKey = kTitleKey,
          .width = kWindowWidth,
          .height = kWindowHeight,
          .mode = ApplicationMode::Tool,
      })
{
    m_panels.push_back(std::make_unique<SceneTreePanel>());
    m_panels.push_back(std::make_unique<InspectorPanel>());
    m_panels.push_back(std::make_unique<FileSystemPanel>());
    auto logPanel = std::make_unique<LogPanel>(m_log);
    m_logPanel = logPanel.get();
    m_panels.push_back(std::move(logPanel));
    m_panels.push_back(std::make_unique<AnimationPanel>());
    m_panels.push_back(std::make_unique<BehaviorTreePanel>());
    m_panels.push_back(std::make_unique<TerrainPanel>());
    m_panels.push_back(std::make_unique<FoliagePanel>());
    auto profilerPanel = std::make_unique<ProfilerPanel>();
    m_profilerPanel = profilerPanel.get();
    m_panels.push_back(std::move(profilerPanel));
    m_panels.push_back(std::make_unique<ViewportPanel>());
    m_panels.push_back(std::make_unique<GamePanel>());
    auto projectSettings = std::make_unique<ProjectSettingsPanel>();
    m_projectSettings = projectSettings.get();
    m_panels.push_back(std::move(projectSettings));
    auto editorSettings = std::make_unique<EditorSettingsPanel>(m_toolchain);
    m_editorSettings = editorSettings.get();
    m_panels.push_back(std::move(editorSettings));
}

EditorContext EditorApp::context()
{
    return {
        .host = m_host,
        .session = m_session,
        .registry = registry(),
        .serializer = m_serializer,
        .actions = m_actions,
        .theme = m_theme,
        .settings = *m_settings,
        .deltaSeconds = m_deltaSeconds,
        .openScene =
            [this](const std::filesystem::path& path) {
                openScene(path);
            },
        .openProjectSettings =
            [this](std::string_view section) {
                m_projectSettings->open(section);
            },
        .maximized = m_maximized,
        .toggleMaximized =
            [this](EditorPanel& panel) {
                toggleMaximized(panel);
            },
    };
}

void EditorApp::onStart()
{
    const auto assets = assetsDirectory();
    const auto userData = userDataDirectory(kApplicationName);
    m_theme.load(assets / kThemeFile, assets);

    const Localization& localization = language().localization();
    for (const std::string& code : localization.availableLanguages()) {
        m_languages.emplace_back(code, localization.displayName(code));
    }

    m_projects = std::make_unique<ProjectManager>(userData / kProjectListFile, m_serializer);
    m_settings = std::make_unique<EditorSettings>(userData / kEditorSettingsFile);
    m_settings->load();
    m_toolchain = loadScriptToolchain(sdkDirectory());
    m_projectManager = std::make_unique<ProjectManagerPanel>(*m_projects, m_theme);

    registerEditorActions(
        m_actions,
        m_session,
        {
            .save =
                [this] {
                    save();
                },
            .closeProject =
                [this] {
                    m_session.refreshModified();
                    m_unsaved.request(m_session.modified(), [this] {
                        closeProject();
                    });
                },
            .quit =
                [this] {
                    m_session.refreshModified();
                    m_unsaved.request(m_session.modified(), [this] {
                        quit();
                    });
                },
            .openProjectSettings =
                [this] {
                    m_projectSettings->open();
                },
            .openEditorSettings =
                [this] {
                    m_editorSettings->open();
                },
            .toggleMaximizedPanel =
                [this] {
                    toggleMaximizedFocused();
                },
            .buildScripts =
                [this] {
                    buildScripts(false);
                },
            .togglePlay =
                [this] {
                    togglePlay();
                },
            .buildGame =
                [this](bool run) {
                    // Сборка берёт сцены с диска: несохранённое предлагается сохранить.
                    m_session.refreshModified();
                    m_unsaved.request(m_session.modified(), [this, run] {
                        buildGame(run);
                    });
                },
            .exportProject =
                [this] {
                    // В архив идут файлы с диска: несохранённое предлагается сохранить.
                    m_session.refreshModified();
                    m_unsaved.request(m_session.modified(), [this] {
                        exportProject();
                    });
                },

        }
    );
}

void EditorApp::toggleMaximized(EditorPanel& panel)
{
    m_maximized = m_maximized == &panel ? nullptr : &panel;
}

void EditorApp::toggleMaximizedFocused()
{
    if (m_maximized) {
        m_maximized = nullptr;

        return;
    }
    for (const auto& panel : m_panels) {
        if (panel->visible() && panel->focused()) {
            m_maximized = panel.get();

            return;
        }
    }
}

void EditorApp::onRendererLost()
{
    for (const auto& panel : m_panels) {
        panel->onRendererLost();
    }
}

void EditorApp::onFocusGained()
{
    m_session.refreshResources();
    buildScripts(true);
}

void EditorApp::togglePlay()
{
    if (m_session.playing()) {
        m_session.stop();

        return;
    }
    if (m_playAfterBuild) {
        m_playAfterBuild = false;

        return;
    }
    // Тихо: если пересобирать нечего, лог остаётся пустым.
    if (buildScripts(true)) {
        m_playAfterBuild = true;
    } else {
        m_session.play();
    }
}

bool EditorApp::buildScripts(bool quiet)
{
    if (!m_session.project()) {
        return false;
    }
    const Project& project = *m_session.project();
    // Без единого .cpp собирать нечего: проект без скриптов не ждёт CMake при открытии.
    if (!hasGameSources(project.directory())) {
        if (!quiet) {
            log::info("The project has no C++ scripts yet: create one in Files");
        }

        return false;
    }
    auto setup = scriptBuildSetup(project, quiet);
    if (!setup) {
        return false;
    }
    m_scriptBuild.request(std::move(*setup));

    return true;
}

std::optional<ScriptBuildSetup> EditorApp::scriptBuildSetup(const Project& project, bool quiet) const
{
    if (!m_toolchain) {
        if (!quiet) {
            log::error("The engine SDK is missing in '{}': scripts cannot be built", toUtf8(sdkDirectory()));
        }

        return std::nullopt;
    }
    return ScriptBuildSetup{
        .projectDirectory = project.directory(),
        .sdkDirectory = sdkDirectory(),
        .toolchain = *toolchain(),
        .compiler = project.settings().get<ScriptsSettings>().compiler,
        .quiet = quiet,
    };
}

std::optional<ScriptToolchain> EditorApp::toolchain() const
{
    if (!m_toolchain) {
        return std::nullopt;
    }
    // Переопределения - каждый раз заново: их меняют в настройках редактора без перезапуска.
    ScriptToolchain toolchain = *m_toolchain;
    applyOverrides(toolchain, m_settings->toolchain);

    return toolchain;
}

void EditorApp::exportProject()
{
    if (!m_session.project()) {
        return;
    }
    const std::filesystem::path directory = m_session.project()->directory();
    const std::filesystem::path start = directory.parent_path()
                                        / fromUtf8(toUtf8(directory.filename()) + std::string(kExportExtension));
    showSaveDialog(
        start,
        std::string_view(kExportExtension).substr(1),
        [this](std::optional<std::filesystem::path> file) {
            if (!file || !m_session.project()) {
                return;
            }
            if (file->extension() != kExportExtension) {
                *file += kExportExtension;
            }
            const Project& project = *m_session.project();
            std::string error;
            if (writeExport(*file, project.directory(), projectExport(project), error)) {
                log::info("Project is exported to '{}'", toUtf8(*file));
            } else {
                log::error("Project is not exported: {}", error);
                m_logPanel->reveal();
            }
        }
    );
}

void EditorApp::buildGame(bool run)
{
    if (!m_session.project() || m_gameBuild.building()) {
        return;
    }
    const Project& project = *m_session.project();
    std::string error;
    auto setup = gameBuildSetup(project, toolchain(), platform::executableDir(), error);
    if (!setup) {
        log::error("The game is not built: {}", error);
        m_logPanel->reveal();

        return;
    }
    setup->run = run;
    m_gameBuild.start(std::move(*setup), project.snapshot(registry()), registry());
}

void EditorApp::onUpdate(float deltaSeconds)
{
    m_log.collect();
    // Спрошено до takeResult: если сборки нет сейчас, взятый итог - последний,
    // новая сборка до конца кадра не начнётся.
    const bool buildSettled = !m_scriptBuild.building();
    // Собранное только что, или собранное другой конфигурацией, чем загружено.
    // Пока игра собирается, её поток читает реестр типов: модуль
    // перезагружается после сборки, итог скриптов до тех пор ждёт.
    const auto built = m_gameBuild.building() ? std::nullopt : m_scriptBuild.takeResult();
    if (built) {
        m_scriptsFailed = !built->succeeded;
        if (built->succeeded && m_session.project() && (built->changed || built->library != m_session.gameLibrary())) {
            m_session.reloadGameModule(built->library);
        }
    }
    if (const auto game = m_gameBuild.takeResult(); game && !game->succeeded && !game->stopped) {
        m_logPanel->reveal();
    }
    if (m_playAfterBuild && buildSettled) {
        m_playAfterBuild = false;
        if (m_scriptsFailed) {
            log::error("Play is cancelled: the scripts did not build, see the errors above");
        } else if (m_session.project()) {
            m_session.play();
        }
    }
    // Отладку, которую показывают окна сцены и игры, идущая сцена собирает
    // с начала кадра.
    if (DebugDraw* debug = m_session.scene().system<DebugDraw>()) {
        debug->setViewerChannels(viewerDebugChannels(*m_settings));
    }
    m_session.setAnimateMaterials(m_settings->viewportAnimateMaterials);
    m_session.update(deltaSeconds, input());
    m_session.impostorBaking().update(renderer());
    setTextInput(m_session.gameWantsTextInput());
    // Камера обновляется в окне сцены, там же известно, над ним ли курсор.
    m_deltaSeconds = deltaSeconds;
}

void EditorApp::onGui()
{
    ImGuizmo::BeginFrame();
    drawMainMenu({
        .host = m_host,
        .session = m_session,
        .actions = m_actions,
        .panels = m_panels,
        .languages = m_languages,
        .theme = m_theme,
        .settings = *m_settings,
        .log = m_log,
        .buildingScripts = m_scriptBuild.building(),
        .scriptsFailed = m_scriptsFailed,
        .showLog = [this] {
            m_logPanel->reveal();
        },
    });

    m_unsaved.draw(m_session);
    m_gameBuildDialog.draw(m_gameBuild);

    if (!m_session.project()) {
        if (auto project = m_projectManager->draw(m_host)) {
            openProject(std::move(*project));
        }

        return;
    }

    m_actions.handleShortcuts(m_session.playing() && m_session.playMode().inputFocused());

    // Закрытая развёрнутая панель возвращает раскладку.
    if (m_maximized && !m_maximized->visible()) {
        m_maximized = nullptr;
    }
    // Пока панель развёрнута, раскладку не показываем, но держим живой:
    // иначе пристыкованные окна выпали бы из неё.
    const ImGuiDockNodeFlags dockFlags = m_maximized ? ImGuiDockNodeFlags_KeepAliveOnly : ImGuiDockNodeFlags_None;
    const ImGuiID dockspace = ImGui::DockSpaceOverViewport(0, nullptr, dockFlags);
    if (!m_layoutChecked) {
        m_layoutChecked = true;
        buildDefaultLayout(dockspace);
    }

    EditorContext frame = context();
    for (const auto& panel : m_panels) {
        if (panel->visible() && (!m_maximized || m_maximized == panel.get())) {
            const ProfileZone zone(panel->id());
            panel->draw(frame);
        }
    }
    // Закрытое окно профайлера своё draw не получает: запись выключается здесь.
    if (!m_profilerPanel->visible()) {
        profiler().setEnabled(false);
        frame.session.services().stats().setProfiling(false);
    }
    if (!m_newWindowsDocked) {
        m_newWindowsDocked = dockNewWindows();
    }
    updateTitle();

    // Ничего не тянут и не печатают: следующая правка будет отдельным шагом отмены.
    if (!ImGui::IsAnyItemActive() && !ImGuizmo::IsUsing()) {
        m_session.finishEdit();
    }

    if (frame.mouseWrapping != m_mouseWrapping) {
        m_mouseWrapping = frame.mouseWrapping;
        setMouseWrapping(frame.mouseWrapping);
    }
    setCursorMode(m_session.gameCursor());
    captureInterfaceInput(frame.mouseCaptured, frame.keyboardCaptured);
}

void EditorApp::onCloseRequested()
{
    m_actions.run(actions::kQuit);
}

void EditorApp::openProject(Project project)
{
    const std::filesystem::path directory = project.directory();
    // Собранное в прошлый раз грузится сразу; сборка после открытия
    // перезагрузит модуль, только если исходники с тех пор менялись.
    const auto setup = scriptBuildSetup(project, true);
    const auto library = setup ? builtGameLibrary(*setup) : std::nullopt;
    m_session.open(std::move(project), library.value_or(std::filesystem::path()));
    EditorContext frame = context();
    for (const auto& panel : m_panels) {
        panel->onProjectOpened(frame);
    }
    updateTitle();

    m_projects->markOpened(directory);
    buildScripts(true);
}

void EditorApp::closeProject()
{
    m_gameBuild.cancel();
    m_scriptBuild.cancel();
    m_scriptsFailed = false;
    m_playAfterBuild = false;
    m_session.close();
    m_mouseWrapping = false;
    setMouseWrapping(false);
    captureInterfaceInput(false, false);
    updateTitle();
    m_projects->refresh();
}

void EditorApp::save()
{
    if (m_session.save()) {
        log::info("Project saved: {}", toUtf8(m_session.scenePath()));
    }
}

void EditorApp::openScene(const std::filesystem::path& path)
{
    if (path == m_session.scenePath()) {
        return;
    }
    // Настройки проекта при смене сцены не теряются: спрашиваем только про сцену.
    m_session.refreshModified();
    m_unsaved.request(m_session.sceneModified(), [this, path] {
        if (!m_session.openScene(path)) {
            log::error("Cannot open scene '{}'", toUtf8(path));
        }
    });
}

void EditorApp::updateTitle()
{
    setTitleDetail(windowTitle(m_session));
}

} // namespace yqlora::editor
