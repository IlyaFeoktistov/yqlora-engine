#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/TypeName.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <string_view>
#include <vector>

namespace yqlora {

class WindZone;

// Канал отладки со стрелками ветра на сетке вокруг камеры окна.
inline constexpr std::string_view kWindFieldDebugChannel = "wind.field";

// Ветер сцены: одно поле скорости из зон WindZone. Растительность, ткань,
// частицы и игра читают его через velocityAt, своих настроек ветра ни у
// кого нет. Время поля - время игры сцены: на паузе порывы стоят.
// Устройство - docs/architecture/wind.md.
//
//   const Vec3 push = wind().velocityAt(sail.worldPosition());
class YQLORA_API WindSystem final : public SceneSystem {
public:
    YQLORA_TYPE(WindSystem, SceneSystem)

    using SceneSystem::SceneSystem;

    // Метры в секунду в точке position (мир) сейчас: сумма зон, каждая со
    // своим весом по краю формы.
    Vec3 velocityAt(const Vec3& position) const;
    // То же в момент time (секунды игры сцены).
    Vec3 velocityAt(const Vec3& position, float time) const;

    const std::vector<WindZone*>& zones() const
    {
        return m_zones;
    }

    void drawDebug(DebugLines& lines, const DebugRequest& request) override;
    void addDebugChannels(DebugChannels& channels) const override;

private:
    friend class WindZone;
    void add(WindZone& zone);
    void remove(const WindZone& zone);

    std::vector<WindZone*> m_zones;
};

} // namespace yqlora
