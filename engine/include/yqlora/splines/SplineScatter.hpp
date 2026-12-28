#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/scene/Prefab.hpp"

#include <vector>

namespace yqlora {

class Node;

inline constexpr float kDefaultScatterSpacing = 2.0f;
inline constexpr float kMinScatterSpacing = 0.05f;

// Экземпляры префаба вдоль сплайна своего узла с шагом spacing: столбы
// забора, фонари, деревья у дороги. Каждый - ребёнок узла, созданный кодом
// (Node::generated): он не пишется в файл сцены и не виден в дереве, а
// строится заново при входе в сцену и когда меняется сплайн или настройки.
// alignToCurve поворачивает экземпляр по рамке сплайна (взгляд вдоль
// кривой), иначе он стоит прямо. Случайный сдвиг (в осях рамки: x - вбок,
// y - вверх, z - вдоль) и поворот вокруг верха - от зерна seed, поэтому
// одни и те же при каждой сборке.
class YQLORA_API SplineScatter final : public Component {
public:
    YQLORA_TYPE(SplineScatter, Component)

    const Ref<Prefab>& prefab() const
    {
        return m_prefab;
    }

    void setPrefab(const Ref<Prefab>& prefab);

    float spacing() const
    {
        return m_spacing;
    }

    void setSpacing(float spacing);

    // Первый экземпляр - на этом расстоянии от начала сплайна, метры.
    float startOffset() const
    {
        return m_startOffset;
    }

    void setStartOffset(float offset);

    bool alignToCurve() const
    {
        return m_alignToCurve;
    }

    void setAlignToCurve(bool align);

    const Vec3& randomOffset() const
    {
        return m_randomOffset;
    }

    void setRandomOffset(const Vec3& offset);

    float randomYawDegrees() const
    {
        return m_randomYawDegrees;
    }

    void setRandomYawDegrees(float degrees);

    int seed() const
    {
        return m_seed;
    }

    void setSeed(int seed);

    // Построить заново сейчас (сплайн и настройки и так перестраивают сами).
    void rebuild();

    // Расставленные экземпляры (их корни), по порядку вдоль кривой.
    const std::vector<NodeId>& instances() const
    {
        return m_instances;
    }

protected:
    void onEnterScene() override;
    void onExitScene() override;

private:
    void clear();

    Ref<Prefab> m_prefab;
    float m_spacing = kDefaultScatterSpacing;
    float m_startOffset = 0.0f;
    bool m_alignToCurve = true;
    Vec3 m_randomOffset{0.0f};
    float m_randomYawDegrees = 0.0f;
    int m_seed = 0;
    std::vector<NodeId> m_instances;
    Connection m_splineChanged;
};

} // namespace yqlora
