#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <map>
#include <memory>
#include <vector>

namespace yqlora {

// Что экземпляр вида берёт из своего префаба: меши с материалами слотов и
// местом в осях корня префаба. Узлы, скрипты и прочие компоненты префаба у
// экземпляра не работают.
struct FoliageParts {
    struct Mesh {
        ResourceId mesh = 0;
        std::vector<ResourceId> materials{};
        Mat4 local{1.0f};
        bool castShadows = true;
        bool receiveShadows = true;
    };

    std::vector<Mesh> meshes{};
    // Данные префаба, из которых сделаны части: другие - префаб перечитан.
    const void* source = nullptr;
};

// Растительность сцены: части видов (префаб разворачивается один раз и
// помнится до перезагрузки его файла) для рисования и столкновений.
class YQLORA_API FoliageSystem final : public SceneSystem {
public:
    YQLORA_TYPE(FoliageSystem, SceneSystem)

    explicit FoliageSystem(Scene& scene);
    ~FoliageSystem() override;

    // Части префаба prefab; пусто - префаба нет или в нём нет мешей. Extract
    // читает сцену через const, поэтому память изменяемая.
    const FoliageParts& parts(ResourceId prefab) const;

private:
    mutable std::map<ResourceId, FoliageParts> m_parts;
};

} // namespace yqlora
