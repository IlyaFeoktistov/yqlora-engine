#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/project/SettingsSection.hpp"

namespace yqlora {

class EngineServices;

// Раздел Debug настроек проекта: что из отладки есть в собранной игре. В
// редакторе, в Play и в игре из папки проекта отладка есть всегда.
class YQLORA_API DebugSettings final : public SettingsSection {
public:
    YQLORA_TYPE(DebugSettings, SettingsSection)

    // Оверлей статистики кадра (действие Statistics) в собранной игре.
    bool statisticsInBuiltGame = false;
};

// Раздел Debug открытого проекта, а без проекта - значения по умолчанию.
YQLORA_API const DebugSettings& debugSettingsOf(const EngineServices& services);

} // namespace yqlora
