#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"

#include <cstdint>
#include <vector>

namespace yqlora {

enum class BlockoutKind : std::uint8_t {
    // Коробка size: полы, платформы, колонны.
    Box,
    // Скат поднимается вдоль +Z до высоты size.y: рампы, крыши.
    Ramp,
    // Треугольная призма с прямым углом внизу: скошенные углы.
    Wedge,
    // Лестница из steps ступеней, поднимается вдоль +Z.
    Stairs,
    // Цилиндр radius x height из segments граней: колонны, башни.
    Cylinder,
    // Стена size с проёмом с круглым верхом.
    Arch,
    // Стена size с прямоугольным проёмом: дверь или окно одним куском.
    Doorway,
    // Стена по ломаной points на земле узла: комната одной фигурой.
    Wall,
};

// Где у фигуры начало её осей по высоте.
enum class BlockoutPivot : std::uint8_t {
    // Фигура стоит на том, на что её поставили.
    Bottom,
    Center,
};

// Самый малый размер фигуры блокаута, м.
inline constexpr float kMinBlockoutSize = 0.01f;
inline constexpr Vec3 kDefaultBlockoutSize{1.0f};
inline constexpr int kDefaultBlockoutSteps = 8;
inline constexpr int kDefaultBlockoutSegments = 24;
inline constexpr float kDefaultBlockoutThickness = 0.2f;
inline constexpr float kDefaultWallHeight = 3.0f;
inline constexpr Vec2 kDefaultOpeningSize{1.0f, 2.0f};
// Меньше этого граней у цилиндра и арки не бывает.
inline constexpr int kMinBlockoutSegments = 3;

// Фигура уровня, пока нет графики: вид и размеры, а меш строится по ним
// (меш из кода у MeshRenderer узла), когда они меняются. Стена, удлинённая
// на 2 м, остаётся коробкой с чистыми гранями, а UV у меша в метрах, так
// что сетка материалов блокаута - метр на любой грани. Сталкивается
// MeshCollider с source Renderer.
class YQLORA_API BlockoutShape final : public Component {
public:
    YQLORA_TYPE(BlockoutShape, Component)

    BlockoutKind kind() const
    {
        return m_kind;
    }

    void setKind(BlockoutKind kind);

    BlockoutPivot pivot() const
    {
        return m_pivot;
    }

    void setPivot(BlockoutPivot pivot);

    // Ширина (X), высота (Y), глубина (Z) у всех видов, кроме цилиндра и стены.
    const Vec3& size() const
    {
        return m_size;
    }

    void setSize(const Vec3& size);

    int steps() const
    {
        return m_steps;
    }

    void setSteps(int steps);

    // Высота одной ступени: по ней видно, поднимется ли персонаж
    // (CharacterController::stepHeight).
    float stepHeight() const
    {
        return m_size.y / static_cast<float>(m_steps);
    }

    // Лестница закрыта с боков; выключено - видны только ступени.
    bool closedSides() const
    {
        return m_closedSides;
    }

    void setClosedSides(bool closed);

    float radius() const
    {
        return m_radius;
    }

    void setRadius(float radius);

    // Высота цилиндра и стены.
    float height() const
    {
        return m_height;
    }

    void setHeight(float height);

    int segments() const
    {
        return m_segments;
    }

    void setSegments(int segments);

    // Толщина верха арки над проёмом и её столбов, толщина стены.
    float thickness() const
    {
        return m_thickness;
    }

    void setThickness(float thickness);

    // Проём Doorway: ширина и высота; сдвиг - середины проёма по X и его
    // низа по Y (0 - дверь до пола, больше - окно).
    const Vec2& openingSize() const
    {
        return m_openingSize;
    }

    void setOpeningSize(const Vec2& size);

    const Vec2& openingOffset() const
    {
        return m_openingOffset;
    }

    void setOpeningOffset(const Vec2& offset);

    // Точки стены на земле узла, (x, z).
    const std::vector<Vec2>& points() const
    {
        return m_points;
    }

    void setPoints(const std::vector<Vec2>& points);

    // Последняя точка стены соединяется с первой.
    bool closed() const
    {
        return m_closed;
    }

    void setClosed(bool closed);

    // Границы фигуры в осях узла.
    Vec3 boundsMin() const;
    Vec3 boundsMax() const;

    // Меш из кода, который рисует MeshRenderer узла; пусто вне сцены.
    ResourceRef mesh() const
    {
        return m_mesh;
    }

protected:
    void onEnterScene() override;
    void onExitScene() override;

private:
    void rebuild();
    void release();

    BlockoutKind m_kind = BlockoutKind::Box;
    BlockoutPivot m_pivot = BlockoutPivot::Bottom;
    Vec3 m_size = kDefaultBlockoutSize;
    int m_steps = kDefaultBlockoutSteps;
    bool m_closedSides = true;
    float m_radius = kDefaultBlockoutSize.x * 0.5f;
    float m_height = kDefaultWallHeight;
    int m_segments = kDefaultBlockoutSegments;
    float m_thickness = kDefaultBlockoutThickness;
    Vec2 m_openingSize = kDefaultOpeningSize;
    Vec2 m_openingOffset{0.0f};
    std::vector<Vec2> m_points{{-2.0f, 0.0f}, {2.0f, 0.0f}};
    bool m_closed = false;
    ResourceRef m_mesh;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::BlockoutKind, "Box", "Ramp", "Wedge", "Stairs", "Cylinder", "Arch", "Doorway", "Wall")
YQLORA_ENUM_NAMES(yqlora::BlockoutPivot, "Bottom", "Center")
