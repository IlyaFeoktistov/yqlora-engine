#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/project/SettingsSection.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/SceneRequests.hpp"

#include <string>
#include <vector>

namespace yqlora {

// Что входит в собранную игру. В пакет идёт всё, до чего можно дойти по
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
};

} // namespace yqlora
