#pragma once

#include "yqlora/editor/ui/gizmos/Gizmo.hpp"
#include "yqlora/math/Math.hpp"

#include <cstdint>
#include <vector>

namespace yqlora::editor {

// Инструмент Блокаут: кнопки "Блок" и "Стена" второй строкой под панелью
// манипуляторов. Блок: нажать на поверхность и тянуть - основание,
// отпустить, двигать мышь - высота, щелчок - готово. Стена: щелчки ставят
// точки, Enter или двойной щелчок заканчивает, щелчок по первой точке
// замыкает. Escape отменяет рисование, а без рисования выключает
// инструмент. Новые фигуры - с материалом блокаута сессии.
class BlockoutToolGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;

private:
    enum class Mode : std::uint8_t {
        Off,
        Block,
        Wall,
    };

    enum class Phase : std::uint8_t {
        Idle,
        Base,
        Height,
    };

    // Возвращает true, если курсор над кнопками.
    bool drawToolbar(const GizmoContext& context);
    bool drawBlock(GizmoContext& context);
    bool drawWall(GizmoContext& context);
    void cancel();

    Mode m_mode = Mode::Off;
    Phase m_phase = Phase::Idle;
    Vec3 m_from{0.0f};
    Vec3 m_to{0.0f};
    Vec3 m_normal{0.0f, 1.0f, 0.0f};
    float m_height = 0.0f;
    std::vector<Vec3> m_points;
};

} // namespace yqlora::editor
