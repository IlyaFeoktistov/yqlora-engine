#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/render/PostProcess.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <vector>

namespace yqlora {

class Camera3D;
class PostProcessVolume;

// Объёмы постобработки сцены и стек настроек кадра: настройки проекта
// (раздел Graphics), поверх - камеры, поверх - объёмы, которые накрывают
// точку взгляда, по возрастанию priority.
class YQLORA_API PostProcessSystem final : public SceneSystem {
public:
    YQLORA_TYPE(PostProcessSystem, SceneSystem)

    using SceneSystem::SceneSystem;

    // Эффекты кадра камеры там, где она стоит.
    PostProcessEffects settingsAt(const Camera3D& camera) const;

    // Эффекты кадра с настройками camera (nullptr - только проекта) и
    // объёмами в точке point: окно сцены редактора смотрит своей камерой с
    // настройками главной.
    PostProcessEffects settingsAt(const Camera3D* camera, const Vec3& point) const;

    // Объёмы в порядке входа в сцену.
    const std::vector<PostProcessVolume*>& volumes() const
    {
        return m_volumes;
    }

private:
    friend class PostProcessVolume;
    void add(PostProcessVolume& volume);
    void remove(const PostProcessVolume& volume);

    std::vector<PostProcessVolume*> m_volumes;
};

} // namespace yqlora
