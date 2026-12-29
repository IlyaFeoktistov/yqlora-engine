#pragma once

#include "yqlora/core/Application.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/ImportLibrary.hpp"
#include "yqlora/scripting/GameModule.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace yqlora {

class StatsReport;

class ScenePreload;
class SplashSequence;

// Коды выхода проигрывателя, кроме 0 (всё хорошо) и 1 (падение).
inline constexpr int kPlayerBadArguments = 2;
inline constexpr int kPlayerNoProject = 3;
inline constexpr int kPlayerNoStartupScene = 4;
// Модуль игры есть (--module или собранный), но не загружается.
inline constexpr int kPlayerBadModule = 5;

// Как запущен проигрыватель.
struct PlayerOptions {
    // Папка проекта, из исходных файлов которой идёт игра (--project).
    std::filesystem::path project;
    // Пакет собранной игры (--package), вместо папки проекта: всё
    // подготовлено, библиотека импорта не подгружается. Нет ни проекта, ни
    // пакета - собранная игра рядом с проигрывателем (builtGameOptions).
    std::filesystem::path package;
    // Библиотека игры (--module); nullopt - последняя собранная в папке
    // сборки проекта, а если её нет - игра без своих скриптов.
    std::optional<std::filesystem::path> module;
    // Выйти с кодом 0 после стольких кадров (--frames); 0 - до закрытия окна.
    int frames = 0;
    // Скрытое окно (--hidden): проверка сборки без экрана.
    bool hidden = false;
    // Полный лог в консоль (--debug).
    bool debug = false;
    // Только подготовленное (--cooked): библиотека импорта не подгружается,
    // как у собранной игры, поэтому видно, что в кэше импорта чего-то нет.
    bool cooked = false;
    // Заставки и с --project (--splash): посмотреть их, не собирая игру.
    bool splash = false;
    // Замер (--stats <файл>): статистика и профайлер пишут каждый кадр после
    // загрузки, при выходе в файл идёт отчёт со средними (StatsReport).
    std::filesystem::path statsReport;
    // Сцена вместо стартовой (--scene <путь от папки проекта>): замер и
    // проверка одного уровня без меню.
    std::string scene;
};

// Аргументы командной строки без имени программы; nullopt и причина в
// error, если они неверны.
YQLORA_API std::optional<PlayerOptions> parsePlayerOptions(
    std::span<const std::string_view> arguments,
    std::string& error
);

// Показывает ли проигрыватель заставки (General): собранная игра (пакет) и
// --splash. Игра из папки проекта начинается сразу со сцены.
YQLORA_API bool playerShowsSplash(const PlayerOptions& options);

// Последняя собранная библиотека игры в папке сборки проекта (по записям
// yqlora_add_game_module, kGameModuleRecordFile); nullopt - ни одной.
YQLORA_API std::optional<std::filesystem::path> findBuiltGameModule(const std::filesystem::path& projectDirectory);

// Имя файла модуля игры в папке собранной игры: сборка кладёт его туда под
// этим именем, проигрыватель ищет его там.
YQLORA_API std::string builtGameModuleFileName();

// Как запускается собранная игра (проигрыватель без --project и --package): пакет
// <name>.ypak и модуль игры из папки directory, где лежит проигрыватель,
// переименованный в name. Модуля может не быть: игра без своих скриптов.
YQLORA_API PlayerOptions builtGameOptions(const std::filesystem::path& directory, std::string_view name);

// Имя папки данных пользователя (лог, выбор экрана) для проекта с именем
// projectName: латинские буквы и цифры из него, а если их нет - общее имя
// проигрывателя. Берётся имя проекта, а не игры: игру переименовывают, а
// сохранённое игроком остаётся на месте.
YQLORA_API std::string playerDataName(std::string_view projectName);

// Проигрыватель: движок в режиме игры без редактора. Открывает проект (из
// папки или из пакета), загружает модуль игры и стартовую сцену и крутит её, пока окно не
// закроют (или frames кадров). Собранная игра сначала показывает заставки,
// а стартовая сцена тем временем читается в фоне; дерево игры строится,
// когда заставки кончились.
class YQLORA_API Player final : public Application {
public:
    // importer - вход библиотеки импорта, если она подгружена: разбирать
    // исходники проекта, которых нет в кэше импорта; nullptr - только
    // подготовленное.
    Player(PlayerOptions options, ImportEntry importer);
    ~Player() override;

protected:
    void onStart() override;
    void onUpdate(float deltaSeconds) override;
    void onFrameExtracted(FrameData& frame) override;
    void onShutdown() override;

private:
    // Дерево игры со стартовой сценой; не загрузилась - выход с кодом.
    void startGame();
    // Показанную заставку можно показывать: её картинка прочитана.
    bool splashReady();

    PlayerOptions m_options;
    ImportEntry m_importer = nullptr;
    std::optional<Project> m_project;
    GameModule m_module;
    int m_framesLeft = 0;
    // Пока идут заставки: они и чтение стартовой сцены с глобальными узлами.
    std::unique_ptr<SplashSequence> m_splash;
    std::unique_ptr<ScenePreload> m_preload;
    std::unique_ptr<StatsReport> m_report;
    // Кадров с начала игры: первые - загрузка, в замер не идут.
    int m_framesPlayed = 0;
};

// main проигрывателя: разбирает аргументы и запускает Player.
YQLORA_API int runPlayer(int argc, char** argv);

} // namespace yqlora
