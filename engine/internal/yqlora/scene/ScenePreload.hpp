#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/resource/ResourceReferences.hpp"

#include <filesystem>
#include <set>
#include <vector>

namespace yqlora {

class EngineServices;

// Чтение в фоне ресурсов и всего, на что они ссылаются (ResourceReferences,
// как у пакета). Сцена или префаб проходятся, только когда пройдены префабы
// их экземпляров, поэтому разворот экземпляров потом ничего не грузит.
// Прочитанное остаётся в кэше ресурсов и после предзагрузки.
class YQLORA_API ScenePreload {
public:
    explicit ScenePreload(const EngineServices& services);

    // Добавить корень: сцену, префаб или любой ресурс проекта. Встроенные и
    // нулевой не грузятся.
    void add(ResourceId id);

    // Шаг между кадрами: выкладывает прочитанное, обходит его ссылки и
    // просит файлы новых. true - всё прочитано (или проекта нет).
    bool step();

    bool done() const
    {
        return m_waiting.empty();
    }

    // Доля прочитанных файлов из уже известных, от 0 до 1; не убывает.
    float progress() const
    {
        return m_progress;
    }

private:
    const EngineServices& m_services;
    ResourceReferences m_references;
    // Ресурсы, которые уже встретились; ждущие - чей файл ещё не прочитан или
    // чьи ссылки ещё не пройдены.
    std::set<ResourceId> m_seen;
    std::vector<ResourceId> m_waiting;
    // Сцены и префабы, чьи ссылки пройдены.
    std::set<ResourceId> m_done;
    std::set<std::filesystem::path> m_files;
    float m_progress = 0.0f;
};

} // namespace yqlora
