#pragma once

#include "yqlora/editor/ScriptBuild.hpp"
#include "yqlora/project/BuildSettings.hpp"
#include "yqlora/project/Project.hpp"

#include <cstddef>
#include <filesystem>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

namespace yqlora {
class TypeRegistry;
} // namespace yqlora

namespace yqlora::editor {

class LogBuffer;

// Что собирать. Поток сборки получает копию и в редактор не заглядывает.
struct GameBuildSetup {
    // Модуль игры с галочками компиляции раздела Build; nullopt - у проекта нет
    // скриптов, игра без модуля.
    std::optional<ScriptBuildSetup> scripts;
    // Папка с проигрывателем, библиотекой движка и его ресурсами (assets):
    // папка редактора, они поставляются вместе.
    std::filesystem::path engineDirectory;
    // Папка компилятора C++: из неё берутся его библиотеки времени
    // выполнения, если игре они нужны (MinGW на Windows).
    std::filesystem::path compilerDirectory;
    // Папка собранной игры; прежняя заменяется целиком, только когда новая готова.
    std::filesystem::path output;
    // Имя игры в именах файлов: проигрыватель и пакет.
    std::string fileName;
    // Запустить собранную игру ("Собрать и запустить") с этими аргументами.
    bool run = false;
    std::vector<std::string> runArguments{};
};

// Шаги сборки по порядку.
enum class GameBuildStep {
    Scripts,
    Resources,
    Folder,
};

struct GameBuildProgress {
    GameBuildStep step = GameBuildStep::Scripts;
    // Доля сделанного в шаге, от 0 до 1.
    float fraction = 0.0f;
};

struct GameBuildResult {
    bool succeeded = false;
    // Сборку остановили (cancel); причина не в ошибке.
    bool stopped = false;
    // Проигрыватель собранной игры: его запускает "Собрать и запустить".
    std::filesystem::path executable;
    // Собранная игра запущена (GameBuildSetup::run).
    bool launched = false;
    // Файлы проекта, подготовленные заново и взятые из кэша импорта.
    std::size_t cooked = 0;
    std::size_t cached = 0;
};

// Папка собранной игры для системы platform: BuildSettings::output (от папки
// проекта, если путь не полный; пусто - kDefaultBuildOutput в папке сборки
// проекта) и в ней папка системы.
std::filesystem::path gameBuildFolder(const Project& project, GamePlatform platform);

// Сборка игры проекта для системы, на которой идёт редактор: папка и имя -
// по проекту, модуль - если у проекта есть скрипты, набором toolchain (с
// переопределениями редактора) с галочками компиляции раздела Build. engineDirectory
// - папка редактора. nullopt с причиной в error, если эта система не среди
// целей раздела или скрипты нечем собрать.
std::optional<GameBuildSetup> gameBuildSetup(
    const Project& project,
    const std::optional<ScriptToolchain>& toolchain,
    const std::filesystem::path& engineDirectory,
    std::string& error
);

// Имя игры в именах файлов: латинские буквы, цифры, '-' и '_' из имени игры
// (General), а если их нет - из имени проекта.
std::string gameFileName(const Project& project);

// Сборка игры в своём потоке: модуль игры (buildGameModule), пакет
// (buildPackage) и папка игры рядом с ними - проигрыватель под именем игры,
// библиотека движка, модуль, ресурсы движка, лицензии. Вывод - в лог с
// источником Build. Сборка одна за раз.
//
// Поток читает реестр типов, поэтому модуль игры в редакторе не
// перезагружается, пока идёт сборка (building).
class GameBuild {
public:
    explicit GameBuild(LogBuffer& log);
    // Останавливает идущую сборку.
    ~GameBuild();

    GameBuild(const GameBuild&) = delete;
    GameBuild& operator=(const GameBuild&) = delete;

    // Главный поток. project - копия проекта для потока (Project::snapshot);
    // registry живёт и не меняется до конца сборки. false, если сборка уже идёт.
    bool start(GameBuildSetup setup, Project project, const TypeRegistry& registry);

    bool building() const;
    GameBuildProgress progress() const;

    // Главный поток: итог законченной сборки, один раз.
    std::optional<GameBuildResult> takeResult();

    // Просит сборку остановиться и не ждёт: она закончится сама с итогом
    // "остановлена" (окно хода не замирает).
    void requestStop();

    // Останавливает сборку и ждёт её; итог - остановленная сборка.
    void cancel();

private:
    void run(const GameBuildSetup& setup, Project& project, const TypeRegistry& registry, std::stop_token stop);
    void setProgress(GameBuildStep step, float fraction);

    LogBuffer& m_log;
    mutable std::mutex m_mutex;
    bool m_running = false;
    GameBuildProgress m_progress;
    std::optional<GameBuildResult> m_result;
    // Копия проекта живёт, пока идёт сборка.
    std::optional<Project> m_project;
    // Последним: уходит первым, пока остальное ещё живо.
    std::jthread m_worker;
};

} // namespace yqlora::editor
