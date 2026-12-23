#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/platform/SharedLibrary.hpp"
#include "yqlora/scripting/ModuleRegistrar.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace yqlora {

class Scene;

// Запись о собранной библиотеке игры: файл с её путём, который пишет
// yqlora_add_game_module (cmake/YqloraGameModule.cmake) в папку сборки.
inline constexpr std::string_view kGameModuleRecordFile = "yqlora_game_module.txt";

// Путь библиотеки из записи в папке сборки buildDirectory; записи нет - nullopt.
YQLORA_API std::optional<std::filesystem::path> readGameModuleRecord(const std::filesystem::path& buildDirectory);
class TypeRegistry;

// Библиотека игры (game.dll, libgame.so) со скриптами: загружается,
// регистрирует свои типы входной функцией (YQLORA_MODULE_ENTRY) и
// выгружается. Модуль игры у проекта один. Регистрирует он только скрипты
// (ModuleRegistrar), поэтому при выгрузке уходят только компоненты: систем
// сцены и разделов настроек у него нет.
class YQLORA_API GameModule {
public:
    // Модуль типов игры в реестре.
    static constexpr std::string_view moduleName()
    {
        return "game";
    }

    explicit GameModule(TypeRegistry& registry);
    // Если модуль ещё загружен, выгружает без сцен: экземпляров его типов к
    // этому моменту быть не должно.
    ~GameModule();

    GameModule(const GameModule&) = delete;
    GameModule& operator=(const GameModule&) = delete;

    // Загружает библиотеку и регистрирует её типы. false, если библиотека не
    // загрузилась, в ней нет входной функции или та бросила исключение (причина
    // в логе): тогда ни одного типа модуля в реестре не остаётся, а библиотека
    // выгружена. Тип с занятым именем не регистрируется, остальные работают;
    // отклонённые в rejected() и в логе.
    bool load(const std::filesystem::path& library);

    // Уничтожает каждый компонент типов модуля в сценах scenes (с onDisable и
    // onStop, пока код ещё загружен), убирает типы из реестра и выгружает
    // библиотеку. Не во время кадра сцены. Экземпляры вне этих сцен (например,
    // в истории правок) владелец уничтожает сам до вызова.
    void unload(std::span<Scene* const> scenes);

    bool loaded() const
    {
        return m_library != nullptr;
    }

    std::span<const RejectedType> rejected() const
    {
        return m_rejected;
    }

private:
    TypeRegistry& m_registry;
    std::unique_ptr<platform::SharedLibrary> m_library;
    std::vector<RejectedType> m_rejected;
};

} // namespace yqlora
