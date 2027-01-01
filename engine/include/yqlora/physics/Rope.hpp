#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/physics/SoftBody.hpp"
#include "yqlora/reflection/Property.hpp"

namespace yqlora {

// Пределы свойств верёвки.
inline constexpr int kMinRopeSegments = 1;
inline constexpr int kMaxRopeSegments = 512;
inline constexpr int kMinRopeSides = 3;
inline constexpr int kMaxRopeSides = 64;
inline constexpr float kMinRopeSize = 0.001f;

// Мягкая верёвка: линия частиц с ограничениями растяжения и изгиба,
// нарисованная трубкой (меш из кода на MeshRenderer узла, материал -
// рендерера). В покое лежит от узла до закреплённого конца в endPosition
// или, со свободным концом, вдоль взгляда узла (-Z) на длину length.
// Закреплённый конец следует за своим узлом (тело, другой узел), пустой
// узел - за узел верёвки.
// Верёвка висит и обвивает; тянуть тела (кран, буксир) - дело цепи тел или
// DistanceJoint. В редактируемой сцене рисуется в позе покоя. Устройство -
// docs/architecture/cloth.md.
class YQLORA_API Rope final : public SoftBody {
public:
    YQLORA_TYPE(Rope, SoftBody)

    // Длина в покое, м; частиц - segments + 1.
    float length() const
    {
        return m_length;
    }

    void setLength(float length);

    int segments() const
    {
        return m_segments;
    }

    void setSegments(int segments);

    // Радиус трубки и столкновения частиц, м, и граней по окружности.
    float radius() const
    {
        return m_radius;
    }

    void setRadius(float radius);

    int sides() const
    {
        return m_sides;
    }

    void setSides(int sides);

    // Масса метра, кг.
    float massPerLength() const
    {
        return m_massPerLength;
    }

    void setMassPerLength(float mass);

    // Закреплены ли начало и конец и за какие узлы они следуют, сохраняя
    // своё место относительно узла; пустой узел - узел верёвки.
    bool pinStart() const
    {
        return m_pinStart;
    }

    void setPinStart(bool pinned);

    bool pinEnd() const
    {
        return m_pinEnd;
    }

    void setPinEnd(bool pinned);

    const NodeRef& startNode() const
    {
        return m_startNode;
    }

    void setStartNode(const NodeRef& node);

    const NodeRef& endNode() const
    {
        return m_endNode;
    }

    void setEndNode(const NodeRef& node);

    // Где лежит закреплённый конец в покое, м, в осях узла верёвки.
    const Vec3& endPosition() const
    {
        return m_endPosition;
    }

    void setEndPosition(const Vec3& position);

    // Точка на доле t длины (0 - начало, 1 - конец) в мире, м: по частицам
    // после последнего шага, вне идущей сцены - в позе покоя.
    Vec3 point(float t) const;

    // Меш трубки, который рисует рендерер узла; пусто - верёвка вне сцены.
    ResourceRef tubeMesh() const
    {
        return m_tube;
    }

protected:
    void onEnterScene() override;
    void onExitScene() override;

private:
    void reshaped();
    // Трубка в позе покоя: в редактируемой сцене и пока мягкого тела нет.
    void drawRest();
    void releaseTube();

    float m_length = 2.0f;
    int m_segments = 24;
    float m_radius = 0.015f;
    int m_sides = 8;
    float m_massPerLength = 0.1f;
    bool m_pinStart = true;
    bool m_pinEnd = false;
    NodeRef m_startNode;
    NodeRef m_endNode;
    Vec3 m_endPosition{0.0f, 0.0f, -2.0f};
    ResourceRef m_tube;
};

} // namespace yqlora
