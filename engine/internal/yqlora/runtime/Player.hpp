#pragma once

#include "yqlora/core/Application.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/scripting/GameModule.hpp"

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace yqlora {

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
    // Библиотека игры (--module); nullopt - последняя собранная в папке
    // сборки проекта, а если её нет - игра без своих скриптов.
    std::optional<std::filesystem::path> module;
    // Выйти с кодом 0 после стольких кадров (--frames); 0 - до закрытия окна.
    int frames = 0;
    // Скрытое окно (--hidden): проверка сборки без экрана.
    bool hidden = false;
    // Полный лог в консоль (--debug).
    bool debug = false;
};

// Аргументы командной строки без имени программы; nullopt и причина в
// error, если они неверны.
YQLORA_API std::optional<PlayerOptions> parsePlayerOptions(
    std::span<const std::string_view> arguments,
    std::string& error
);

// Последняя собранная библиотека игры в папке сборки проекта (по записям
// yqlora_add_game_module, kGameModuleRecordFile); nullopt - ни одной.
YQLORA_API std::optional<std::filesystem::path> findBuiltGameModule(const std::filesystem::path& projectDirectory);

// Имя папки данных пользователя (лог, выбор экрана) для проекта с именем
// projectName: латинские буквы и цифры из него, а если их нет - общее имя
// проигрывателя. Берётся имя проекта, а не игры: игру переименовывают, а
// сохранённое игроком остаётся на месте.
YQLORA_API std::string playerDataName(std::string_view projectName);

// Проигрыватель: движок в режиме игры без редактора. Открывает проект,
// загружает модуль игры и стартовую сцену и крутит её, пока окно не
// закроют (или frames кадров).
class YQLORA_API Player final : public Application {
public:
    explicit Player(PlayerOptions options);
    ~Player() override;

protected:
    void onStart() override;
    void onUpdate(float deltaSeconds) override;
    void onShutdown() override;

private:
    PlayerOptions m_options;
    std::optional<Project> m_project;
    GameModule m_module;
    int m_framesLeft = 0;
};

// main проигрывателя: разбирает аргументы и запускает Player.
YQLORA_API int runPlayer(int argc, char** argv);

} // namespace yqlora
