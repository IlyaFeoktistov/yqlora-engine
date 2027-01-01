#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Layers.hpp"

#include <vector>

namespace yqlora {

// Пределы свойств ткани.
inline constexpr float kMinClothMass = 0.001f;
inline constexpr int kMinClothIterations = 1;
inline constexpr int kMaxClothIterations = 64;
// Вес закрепления: 0 - вершина закреплена, 1 - свободна.
inline constexpr float kPinnedWeight = 0.0f;
inline constexpr float kFreeWeight = 1.0f;

// Группа вершин, закреплённых за другим узлом, а не за узлом ткани: плащ
// на плечах персонажа. Вершины - номера частиц (Cloth::vertexCount).
struct ClothAnchor {
    NodeRef node;
    std::vector<int> vertices;

    bool operator==(const ClothAnchor&) const = default;
};

// Ткань: флаг, штора, плащ, навес. Меш MeshRenderer узла становится мягким
// телом Jolt, которое висит на закреплённых вершинах, сталкивается с телами
// и персонажами и тянет за собой рисуемый меш. Вершины меша отрисовки с
// одним положением (швы развёртки) - одна частица; номера вершин в API -
// номера частиц, в порядке первого появления в меше. Мягкое тело есть
// только в идущей сцене. Устройство - docs/architecture/cloth.md.
class YQLORA_API Cloth final : public Component {
public:
    YQLORA_TYPE(Cloth, Component)

    // Жёсткость на растяжение рёбер, на сдвиг (перекос клеток) и на изгиб
    // между соседними треугольниками, от 0 до 1. Сдвиг и изгиб 0 -
    // ограничений нет совсем.
    float stretchStiffness() const
    {
        return m_stretchStiffness;
    }

    void setStretchStiffness(float stiffness);

    float shearStiffness() const
    {
        return m_shearStiffness;
    }

    void setShearStiffness(float stiffness);

    float bendStiffness() const
    {
        return m_bendStiffness;
    }

    void setBendStiffness(float stiffness);

    // Масса квадратного метра, кг.
    float massPerArea() const
    {
        return m_mass;
    }

    void setMassPerArea(float mass);

    // Доля скорости, которую вершины теряют за секунду (dv/dt = -damping * v).
    float damping() const
    {
        return m_damping;
    }

    void setDamping(float damping);

    // Трение и упругость ткани; пусто - материал по умолчанию из раздела
    // Physics настроек проекта.
    Ref<PhysicsMaterialData> material() const
    {
        return m_material;
    }

    void setMaterial(Ref<PhysicsMaterialData> material);

    // Радиус столкновения вершин, м: ткань лежит на такой высоте над
    // поверхностью и не мерцает в ней.
    float thickness() const
    {
        return m_thickness;
    }

    void setThickness(float thickness);

    // Насколько вершина с весом закрепления w между 0 и 1 может отойти от
    // своего места у якоря: w * pinDistance, м.
    // Точность - как сходится решатель: тяжёлая ткань под вершиной при
    // малом числе итераций оттягивает её дальше.
    float pinDistance() const
    {
        return m_pinDistance;
    }

    void setPinDistance(float distance);

    // Итерации решателя за шаг: больше - ткань тянется меньше, но дороже.
    int iterations() const
    {
        return m_iterations;
    }

    void setIterations(int iterations);

    // Воздух. Сопротивление грани поперёк неё и подъём вбок от встречного
    // потока: коэффициенты, как у пластины (около 1 и меньше). Ветер
    // считается умноженным на windInfluence: 0 - ткань ветра не чувствует,
    // но сопротивление воздуха остаётся.
    float dragCoefficient() const
    {
        return m_dragCoefficient;
    }

    void setDragCoefficient(float coefficient);

    float liftCoefficient() const
    {
        return m_liftCoefficient;
    }

    void setLiftCoefficient(float coefficient);

    float windInfluence() const
    {
        return m_windInfluence;
    }

    void setWindInfluence(float influence);

    // Бюджет скорости. Ближе simulateDistance к главной камере ткань идёт с
    // iterations, до reducedDistance и вне экрана - с reducedIterations,
    // дальше замирает и едет с узлом в последней позе, м. Ткань с частицами
    // больше maxVertices не симулируется совсем.
    int reducedIterations() const
    {
        return m_reducedIterations;
    }

    void setReducedIterations(int iterations);

    float simulateDistance() const
    {
        return m_simulateDistance;
    }

    void setSimulateDistance(float distance);

    float reducedDistance() const
    {
        return m_reducedDistance;
    }

    void setReducedDistance(float distance);

    int maxVertices() const
    {
        return m_maxVertices;
    }

    void setMaxVertices(int vertices);

    // Замерла ли ткань сейчас (дальность, бюджет, maxVertices) и с
    // какими итерациями идёт; вне идущей сцены - замерла, 0.
    bool frozen() const;
    int activeIterations() const;

    // Слои, с которыми ткань сталкивается (поверх матрицы слоёв проекта), и
    // сталкивается ли она с персонажами.
    LayerMask collisionLayers() const
    {
        return m_collisionLayers;
    }

    void setCollisionLayers(LayerMask mask);

    bool collideWithCharacters() const
    {
        return m_collideWithCharacters;
    }

    void setCollideWithCharacters(bool collide);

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

    // Толкает вершины ближе radius к position (м, в мире): скорость каждой
    // меняется на impulse, делённый на их общую массу (Н*с).
    void addImpulse(const Vec3& position, const Vec3& impulse, float radius);
    // Переносит ткань целиком вслед за узлом, сдвинутым с прошлого шага,
    // сохраняя её форму и скорости в осях узла: без этого закреплённые
    // вершины прыгнули бы, а свободные потянулись бы через весь мир.
    void teleport();

    // Частиц ткани и положение частицы в мире, м. Вне идущей сцены частиц
    // нет: 0 и нулевое положение.
    int vertexCount() const;
    Vec3 vertexPosition(int vertex) const;

protected:
    void onEnterScene() override;
    void onExitScene() override;

private:
    // Мягкое тело нужно построить заново.
    void changed();
    // Значения, которые применяются к готовому телу.
    void tuned();

    float m_stretchStiffness = 1.0f;
    float m_shearStiffness = 0.9f;
    float m_bendStiffness = 0.3f;
    float m_mass = 0.3f;
    float m_damping = 0.1f;
    Ref<PhysicsMaterialData> m_material;
    float m_thickness = 0.01f;
    float m_pinDistance = 0.1f;
    int m_iterations = 8;
    float m_dragCoefficient = 1.0f;
    float m_liftCoefficient = 0.5f;
    float m_windInfluence = 1.0f;
    int m_reducedIterations = 3;
    float m_simulateDistance = 30.0f;
    float m_reducedDistance = 80.0f;
    int m_maxVertices = 4096;
    LayerMask m_collisionLayers = kAllLayers;
    bool m_collideWithCharacters = true;
    std::vector<float> m_pinWeights;
    std::vector<ClothAnchor> m_anchors;
};

} // namespace yqlora

YQLORA_RECORD(
    yqlora::ClothAnchor,
    field("node", &yqlora::ClothAnchor::node),
    field("vertices", &yqlora::ClothAnchor::vertices)
)
