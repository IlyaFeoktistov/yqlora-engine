#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/project/SettingsSection.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/SceneRequests.hpp"
#include "yqlora/scripting/ScriptsSettings.hpp"

#include <string>
#include <vector>

namespace yqlora {

// Системы, под которые собирается игра. Модуль игры - код C++, поэтому игра
// для системы собирается на ней самой.
enum class GamePlatform {
    Windows,
    Linux,
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::GamePlatform, "Windows", "Linux")

namespace yqlora {

// Система, на которой работает эта программа: под неё сборка и идёт.
YQLORA_API GamePlatform currentGamePlatform();

// Что входит в собранную игру и как она собирается. В пакет идёт всё, до чего можно дойти по
// ссылкам от настроек проекта (стартовая сцена, глобальные узлы) и от этих
// сцен, и всё из этих папок.
class YQLORA_API BuildSettings final : public SettingsSection {
public:
    YQLORA_TYPE(BuildSettings, SettingsSection)

    // Сцены игры кроме стартовой, на которые не ссылается ни одно поле:
    // скрипт берёт их по ID, который считает сам.
    std::vector<Ref<SceneFile>> scenes;
    // Папки проекта (пути от его папки), всё из которых идёт в пакет: ресурсы,
    // которые скрипт находит по имени.
    // TODO: выбор папки в инспекторе вместо строки - вместе с разделом Build
    // в редакторе (B.5).
    std::vector<std::string> alwaysInclude;
    // Под какие системы собирается игра; собирается та, на которой идёт
    // сборка, остальные - на своих системах.
    std::vector<GamePlatform> targets{GamePlatform::Windows, GamePlatform::Linux};
    // Модуль игры собирается так; у редактора своя конфигурация (Scripts).
    ScriptConfiguration configuration = ScriptConfiguration::Release;
    // Папка собранных игр: путь от папки проекта или полный. Пусто - папка
    // в сборке проекта (kDefaultBuildOutput). Игра для системы - в её папке.
    std::string output;
};

// Папка собранных игр по умолчанию, в папке сборки проекта: её не видят ни
// ресурсы, ни git.
inline constexpr std::string_view kDefaultBuildOutput = "game";

} // namespace yqlora
