#pragma once

#include "yqlora/debug/DebugChannels.hpp"
#include "yqlora/editor/CodeEditor.hpp"
#include "yqlora/editor/ScriptToolchain.hpp"
#include "yqlora/editor/Snapping.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/Node.hpp"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace yqlora::editor {

// Привычки человека в редакторе: переживают перезапуск, в проект не идут
// (настройки проекта - другое, см. docs/architecture/project-settings.md).
// Файл в папке пользователя, рядом с настройками движка.
class EditorSettings {
public:
    explicit EditorSettings(std::filesystem::path file);

    // Нет файла или он повреждён - остаются значения по умолчанию.
    void load();
    bool save() const;

    // Маленькое окно с картинкой через выбранную камеру в углу окна сцены.
    bool cameraPreview = true;
    // Play без звука: кнопка рядом с Play, Pause и Stop.
    bool playMuted = false;
    // Небо сцены за объектами в окне сцены; выключено - цвет темы. Свет
    // неба сцену освещает в любом случае.
    bool viewportSky = true;
    // Постобработка главной камеры (и объёмов там, где камера редактора) в
    // окне сцены; выключено - кадр без эффектов, с экспозицией камеры.
    bool viewportPostProcess = true;
    // Открытый префаб без своего неба и солнца освещается светом новой
    // сцены (PreviewLighting); выключено - только своим.
    bool viewportPreviewLighting = true;
    // Отладка: освещённое в окне сцены подкрашено цветом каскада тени солнца.
    bool viewportShadowCascades = false;
    // Время материалов в редактируемой сцене идёт: трава качается, вода
    // течёт; выключено - стоит (снимки, сравнение).
    bool viewportAnimateMaterials = true;
    // Каналы отладочной отрисовки (DebugDraw), которые показывают окно
    // сцены и окно игры: меню "Гизмо" каждого окна.
    DebugChannels sceneDebugChannels{std::string(kDefaultDebugChannel)};
    DebugChannels gameDebugChannels;
    // Разрешение окна "Игра" в пикселях: игра и её интерфейс видны такими,
    // как на экране этого размера, вписанными в окно. Нули - по размеру окна.
    Vec2 gameResolution{0.0f};
    // Что сохранять, когда узел перетаскивают к другому родителю в дереве;
    // nullopt - спрашивать каждый раз. Меняется в меню "Правка".
    std::optional<KeepWorld> reparentKeepWorld;
    // Привязка при перемещении: кнопки на панели окна вида.
    SnapSettings snap;
    // Пути вместо записанных движком в sdk/toolchain.json.
    ToolchainOverrides toolchain;
    // Где открываются файлы кода и места ошибок.
    CodeEditorSetting codeEditor;

    // Последние добавленные типы узлов и компонентов по папкам проектов
    // (полка "Недавние" окна выбора, см. rememberRecentType).
    // TODO: ключ - путь проекта: перенесённый проект теряет список, а списки
    // удалённых проектов копятся. Ключом мог бы стать постоянный ID проекта.
    std::map<std::string, std::vector<std::string>> recentTypes;

    // Недавние типы проекта в папке project; создаёт пустой список.
    std::vector<std::string>& recentTypesOf(const std::filesystem::path& project);

private:
    std::filesystem::path m_file;
};

// Каналы, которые показывает хоть одно окно: их собирает идущая сцена.
DebugChannels viewerDebugChannels(const EditorSettings& settings);

} // namespace yqlora::editor
