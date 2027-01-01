#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Layers.hpp"

namespace yqlora {

// Пределы свойств мягких тел.
inline constexpr float kMinSoftBodyMass = 0.001f;
inline constexpr int kMinSoftBodyIterations = 1;
inline constexpr int kMaxSoftBodyIterations = 64;

// Общее у ткани (Cloth) и верёвки (Rope): мягкое тело Jolt из частиц, которое
// сталкивается с телами и персонажами, чувствует ветер и воздух и идёт по
// бюджету скорости. Мягкое тело есть только в идущей сцене; его вид и
// закрепление задаёт наследник. Устройство - docs/architecture/cloth.md.
class YQLORA_API SoftBody : public Component {
public:
    YQLORA_TYPE(SoftBody, Component)

    // Жёсткость на растяжение и на изгиб, от 0 до 1. Изгиб 0 - ограничений
    // изгиба нет совсем.
    float stretchStiffness() const
    {
        return m_stretchStiffness;
    }

    void setStretchStiffness(float stiffness);

    float bendStiffness() const
    {
        return m_bendStiffness;
    }

    void setBendStiffness(float stiffness);

    // Доля скорости, которую частицы теряют за секунду (dv/dt = -damping * v).
    float damping() const
    {
        return m_damping;
    }

    void setDamping(float damping);

    // Трение и упругость; пусто - материал по умолчанию из раздела Physics
    // настроек проекта.
    Ref<PhysicsMaterialData> material() const
    {
        return m_material;
    }

    void setMaterial(Ref<PhysicsMaterialData> material);

    // Итерации решателя за шаг: больше - тело тянется меньше, но дороже.
    int iterations() const
    {
        return m_iterations;
    }

    void setIterations(int iterations);

    // Воздух. Сопротивление грани (у верёвки - отрезка) поперёк неё и
    // подъём вбок от встречного потока: коэффициенты, как у пластины (около
    // 1 и меньше). Ветер считается умноженным на windInfluence: 0 - тело
    // ветра не чувствует, но сопротивление воздуха остаётся.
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

    // Бюджет скорости. Ближе simulateDistance к главной камере тело идёт с
    // iterations, до reducedDistance и вне экрана - с reducedIterations,
    // дальше замирает и едет с узлом в последней позе, м. Тело с частицами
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

    // Слои, с которыми тело сталкивается (поверх матрицы слоёв проекта), и
    // сталкивается ли оно с персонажами.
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

    // Толкает частицы ближе radius к position (м, в мире): скорость каждой
    // меняется на impulse, делённый на их общую массу (Н*с).
    void addImpulse(const Vec3& position, const Vec3& impulse, float radius);
    // Переносит тело целиком вслед за узлом, сдвинутым с прошлого шага,
    // сохраняя его форму и скорости в осях узла: без этого закреплённые
    // частицы прыгнули бы, а свободные потянулись бы через весь мир.
    void teleport();

    // Частиц тела и положение частицы в мире, м, после последнего шага. Вне
    // идущей сцены частиц нет: 0 и нулевое положение.
    int vertexCount() const;
    Vec3 vertexPosition(int vertex) const;

    // Замерло ли тело сейчас (дальность, бюджет, maxVertices) и с какими
    // итерациями идёт; вне идущей сцены - замерло, 0.
    bool frozen() const;
    int activeIterations() const;

protected:
    SoftBody() = default;

    void onEnterScene() override;
    void onExitScene() override;

    // Мягкое тело нужно построить заново.
    void changed();
    // Значения, которые применяются к готовому телу.
    void tuned();

private:
    float m_stretchStiffness = 1.0f;
    float m_bendStiffness = 0.3f;
    float m_damping = 0.1f;
    Ref<PhysicsMaterialData> m_material;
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
};

} // namespace yqlora
