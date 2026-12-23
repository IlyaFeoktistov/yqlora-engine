#include "yqlora/ui/UiDrawList.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace yqlora {

namespace {

constexpr std::uint32_t kQuadVertices = 6;

Vec2 apply(const Mat3& transform, const Vec2& point)
{
    return Vec2(transform * Vec3(point, 1.0f));
}

// Отрезок [start, start + length] по одной оси, разрезанный на начало,
// середину и конец длин first и last (сжатых, если не помещаются).
std::array<float, 4> sliceAxis(float start, float length, float first, float last)
{
    const float corners = first + last;
    const float shrink = corners > length && corners > 0.0f ? length / corners : 1.0f;

    return {start, start + first * shrink, start + length - last * shrink, start + length};
}

} // namespace

void UiDrawList::pushClip(const Rect& rect)
{
    m_clips.push_back(m_clips.empty() ? rect : intersection(m_clips.back(), rect));
}

void UiDrawList::popClip()
{
    if (!m_clips.empty()) {
        m_clips.pop_back();
    }
}

void UiDrawList::addRect(const Rect& rect, const Vec4& color, ResourceId texture, const Rect& uv)
{
    addQuad(rect, uv, color, texture);
}

void UiDrawList::addNineSlice(
    const Rect& rect,
    const Vec4& color,
    ResourceId texture,
    const Vec2& size,
    const Vec4& borders,
    float borderScale
)
{
    if (size.x <= 0.0f || size.y <= 0.0f) {
        addQuad(rect, {Vec2(0.0f), Vec2(1.0f)}, color, texture);

        return;
    }
    // Границы: x - левая, y - верхняя, z - правая, w - нижняя.
    const std::array<float, 4>
        xs = sliceAxis(rect.position.x, rect.size.x, borders.x * borderScale, borders.z * borderScale);
    const std::array<float, 4>
        ys = sliceAxis(rect.position.y, rect.size.y, borders.y * borderScale, borders.w * borderScale);
    const std::array<float, 4> us{0.0f, borders.x / size.x, 1.0f - borders.z / size.x, 1.0f};
    const std::array<float, 4> vs{0.0f, borders.y / size.y, 1.0f - borders.w / size.y, 1.0f};
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            const Rect part{{xs[column], ys[row]}, {xs[column + 1] - xs[column], ys[row + 1] - ys[row]}};
            if (part.size.x <= 0.0f || part.size.y <= 0.0f) {
                continue;
            }
            const Rect partUv{{us[column], vs[row]}, {us[column + 1] - us[column], vs[row + 1] - vs[row]}};
            addQuad(part, partUv, color, texture);
        }
    }
}

void UiDrawList::addBox(const Rect& rect, const Vec4& color, const UiBox& box)
{
    const std::size_t first = m_vertices.size();
    addQuad(rect, {Vec2(0.0f), Vec2(1.0f)}, color, 0);
    const Vec2 half = rect.size * 0.5f;
    const float radius = std::clamp(box.cornerRadius, 0.0f, std::min(half.x, half.y));
    for (std::size_t i = first; i < m_vertices.size(); ++i) {
        UiVertex& vertex = m_vertices[i];
        // Угол квадрата по его координатам текстуры (0 или 1 по каждой оси).
        vertex.uv = (vertex.uv - Vec2(0.5f)) * rect.size;
        vertex.box = Vec4(half, radius, std::max(box.borderWidth, 0.0f));
        vertex.borderColor = box.borderColor;
    }
}

void UiDrawList::addGlyph(const Rect& rect, const Rect& pixels, const Vec4& color, ResourceId texture)
{
    addQuad(rect, pixels, color, texture, true);
}

void UiDrawList::clear()
{
    m_transform = Mat3(1.0f);
    m_clips.clear();
    m_vertices.clear();
    m_batches.clear();
}

void UiDrawList::addQuad(const Rect& rect, const Rect& uv, const Vec4& color, ResourceId texture, bool distanceField)
{
    UiDrawBatch& batch = batchFor(texture, distanceField);
    const auto corner = [&](float fx, float fy) {
        const Vec2 local = rect.position + rect.size * Vec2(fx, fy);

        return UiVertex{apply(m_transform, local), uv.position + uv.size * Vec2(fx, fy), color};
    };
    const UiVertex topLeft = corner(0.0f, 0.0f);
    const UiVertex topRight = corner(1.0f, 0.0f);
    const UiVertex bottomRight = corner(1.0f, 1.0f);
    const UiVertex bottomLeft = corner(0.0f, 1.0f);
    m_vertices.insert(m_vertices.end(), {topLeft, bottomLeft, bottomRight, topLeft, bottomRight, topRight});
    batch.vertexCount += kQuadVertices;
}

UiDrawBatch& UiDrawList::batchFor(ResourceId texture, bool distanceField)
{
    const std::optional<Rect> current = clip();
    const UiDrawBatch* last = m_batches.empty() ? nullptr : &m_batches.back();
    if (!last || last->texture != texture || last->clip != current || last->distanceField != distanceField) {
        m_batches.push_back({
            .texture = texture,
            .clip = current,
            .distanceField = distanceField,
            .firstVertex = static_cast<std::uint32_t>(m_vertices.size()),
        });
    }

    return m_batches.back();
}

Rect transformedBounds(const Mat3& transform, const Rect& rect)
{
    Vec2 min(apply(transform, rect.position));
    Vec2 max(min);
    for (const Vec2& corner :
         {rect.position + Vec2(rect.size.x, 0.0f), rect.max(), rect.position + Vec2(0.0f, rect.size.y)}) {
        const Vec2 point = apply(transform, corner);
        min = glm::min(min, point);
        max = glm::max(max, point);
    }

    return {min, max - min};
}

} // namespace yqlora
