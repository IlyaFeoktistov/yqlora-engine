#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/physics/SoftBody.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"

#include <vector>

namespace yqlora {

// Вес закрепления: 0 - вершина закреплена, 1 - свободна.
inline constexpr float kPinnedWeight = 0.0f;
inline constexpr float kFreeWeight = 1.0f;

// Группа вершин, закреплённых за другим узлом, а не за узлом ткани: плащ
// на плечах персонажа. Вершины - номера частиц (SoftBody::vertexCount).
struct ClothAnchor {
    NodeRef node;
    std::vector<int> vertices;

    bool operator==(const ClothAnchor&) const = default;
};

// Ткань: флаг, штора, плащ, навес. Частицы мягкого тела - вершины меша
// симуляции simMesh (пусто - меша MeshRenderer узла); вершины с одним
// положением (швы развёртки) - одна частица, номера вершин в API - номера
// частиц в порядке первого появления в меше. Меш отрисовки привязан к мешу
// симуляции и рисуется по его частицам. Устройство -
// docs/architecture/cloth.md.
class YQLORA_API Cloth final : public SoftBody {
public:
    YQLORA_TYPE(Cloth, SoftBody)

    // Жёсткость на сдвиг (перекос клеток), от 0 до 1; 0 - ограничений нет.
    float shearStiffness() const
    {
        return m_shearStiffness;
    }

    void setShearStiffness(float stiffness);

    // Масса квадратного метра, кг.
    float massPerArea() const
    {
        return m_massPerArea;
    }

    void setMassPerArea(float mass);

    // Радиус столкновения вершин, м: ткань лежит на такой высоте над
    // поверхностью и не мерцает в ней.
    float thickness() const
    {
        return m_thickness;
    }

    void setThickness(float thickness);

    // Грубый меш, который симулируется вместо меша отрисовки (в тех же
    // осях узла); пусто - симулируется сам меш отрисовки.
    ResourceRef simMesh() const
    {
        return m_simMesh;
    }

    void setSimMesh(ResourceRef mesh);

    // Насколько вершина с весом закрепления w между 0 и 1 может отойти от
    // своего места у якоря: w * pinDistance, м. Точность - как сходится
    // решатель: тяжёлая ткань под вершиной при малом числе итераций
    // оттягивает её дальше.
    float pinDistance() const
    {
        return m_pinDistance;
    }

    void setPinDistance(float distance);

    // Веса закрепления по вершинам; за концом списка вершины свободны.
    const std::vector<float>& pinWeights() const
    {
        return m_pinWeights;
    }

    void setPinWeights(std::vector<float> weights);
    float pinWeight(int vertex) const;
    void setPinWeight(int vertex, float weight);

    // Вершины, закреплённые за другими узлами; остальные закреплённые
    // следуют за узлом ткани.
    const std::vector<ClothAnchor>& anchors() const
    {
        return m_anchors;
    }

    void setAnchors(std::vector<ClothAnchor> anchors);

    // Закрепляет вершину за узлом (пустой или узел ткани - за ней самой):
    // дальше она следует за ним, сохраняя своё место относительно него.
    void pin(int vertex, const NodeRef& node);
    // Освобождает вершину: сорвать флаг с древка.
    void unpin(int vertex);

private:
    float m_shearStiffness = 0.9f;
    float m_massPerArea = 0.3f;
    float m_thickness = 0.01f;
    ResourceRef m_simMesh;
    float m_pinDistance = 0.1f;
    std::vector<float> m_pinWeights;
    std::vector<ClothAnchor> m_anchors;
};

} // namespace yqlora

YQLORA_RECORD(
    yqlora::ClothAnchor,
    field("node", &yqlora::ClothAnchor::node),
    field("vertices", &yqlora::ClothAnchor::vertices)
)
