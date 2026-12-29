#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/MeshData.hpp"

#include <array>
#include <span>
#include <vector>

namespace yqlora {

// Пирамида видимости: шесть плоскостей (a, b, c, d), внутри - a*x + b*y +
// c*z + d >= 0. Из матрицы вида и проекции по соглашению движка (глубина
// клипа 0..1).
struct Frustum {
    std::array<Vec4, 6> planes{};
};

YQLORA_API Frustum frustumFromMatrix(const Mat4& viewProjection);

// Пересекает ли коробка пирамиду или лежит в ней. Консервативно: коробку у
// угла пирамиды может признать видимой, невидимую - никогда.
YQLORA_API bool intersects(const Frustum& frustum, const Bounds& bounds);

// Коробка по осям вокруг bounds, преобразованной matrix.
YQLORA_API Bounds transformBounds(const Bounds& bounds, const Mat4& matrix);

// Что рисует вид и в каком порядке: сначала непрозрачное, потом прозрачное.
// Между ними встаёт небо: оно закрывает только пустые пиксели и должно
// оказаться за прозрачным.
struct PreparedView {
    std::vector<const DrawItem*> items{};
    // Первые opaqueCount элементов items непрозрачные.
    std::size_t opaqueCount = 0;
    // Элементы слоёв вида, отсечённые пирамидой его камеры.
    std::size_t culled = 0;
};

// Prepare одного вида: что из кадра вид рисует и в каком порядке. Слой в
// маске вида, границы в пирамиде его камеры. Сначала непрозрачное, группами
// по конвейеру и материалу, внутри группы спереди назад; потом прозрачное
// сзади вперёд. Элементы только для теней вид не рисует. materials -
// FrameData::materials.
YQLORA_API PreparedView
prepareView(std::span<const DrawItem> items, std::span<const FrameMaterial> materials, const ViewData& view);

// Эмиттеры частиц, которые рисует вид: сначала с непрозрачными
// материалами, потом остальные сзади вперёд по центру их границ.
struct PreparedParticles {
    std::vector<const ParticleDrawItem*> items{};
    std::size_t opaqueCount = 0;
};

// TODO: прозрачные эмиттеры рисуются после всех прозрачных мешей, а не
// вперемешку с ними по расстоянию: дым за стеклом окажется перед ним.
// Нужен общий список прозрачного из мешей и эмиттеров.
YQLORA_API PreparedParticles prepareParticles(
    std::span<const ParticleDrawItem> items,
    std::span<const FrameMaterial> materials,
    const ViewData& view
);

} // namespace yqlora
