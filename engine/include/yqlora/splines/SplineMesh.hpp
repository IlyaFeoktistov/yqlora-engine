#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

#include <cstdint>

namespace yqlora {

struct MeshData;
class Spline;

// Как меш ложится вдоль сплайна: Repeat - целое число копий подряд, каждая
// чуть сжата или растянута, чтобы ровно лечь на длину; Stretch - одна копия
// на всю длину.
enum class SplineMeshMode : std::uint8_t {
    Repeat,
    Stretch,
};

// Меш вдоль сплайна своего узла: дорога, рельс, труба, бордюр. Исходный
// меш идёт вдоль своей оси -Z (X - вбок, Y - вверх); его вершины гнутся по
// рамке сплайна с её креном. Готовый меш строится кодом и рисуется
// MeshRenderer узла (как фигура блокаута); MeshCollider с источником
// Renderer сталкивается с ним. Перестраивается, когда меняется сплайн или
// настройки.
class YQLORA_API SplineMesh final : public Component {
public:
    YQLORA_TYPE(SplineMesh, Component)

    ResourceRef sourceMesh() const
    {
        return m_sourceMesh;
    }

    void setSourceMesh(ResourceRef mesh);

    SplineMeshMode mode() const
    {
        return m_mode;
    }

    void setMode(SplineMeshMode mode);

    // Построить заново сейчас (сплайн и настройки и так перестраивают сами).
    void rebuild();

    // Копий исходного меша в последней сборке.
    int copies() const
    {
        return m_copies;
    }

protected:
    void onEnterScene() override;
    void onExitScene() override;

private:
    void release();

    ResourceRef m_sourceMesh;
    SplineMeshMode m_mode = SplineMeshMode::Repeat;
    ResourceRef m_mesh;
    int m_copies = 0;
    Connection m_splineChanged;
};

// Готовый меш: исходный source, уложенный вдоль spline по mode, в осях узла
// сплайна; copies - сколько копий легло. Пустой - сплайна или меша нет.
YQLORA_API MeshData
bendAlongSpline(const MeshData& source, const Spline& spline, SplineMeshMode mode, int* copies = nullptr);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::SplineMeshMode, "Repeat", "Stretch")
