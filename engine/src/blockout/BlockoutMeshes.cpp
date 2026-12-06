#include "yqlora/blockout/BlockoutMeshes.hpp"

#include "yqlora/blockout/BlockoutShape.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace yqlora {

namespace {

// Плоский профиль: точки и треугольники в осях (a, b). Выдавливание по
// третьей оси даёт тело: крышки - сам профиль, бока - его граничные рёбра.
// Профиль без Т-образных стыков (вершина на середине чужого ребра), поэтому
// тело замкнуто: каждое ребро общее у двух треугольников.
struct Profile {
    std::vector<Vec2> points;
    std::vector<std::uint32_t> triangles;

    std::uint32_t add(const Vec2& point)
    {
        points.push_back(point);

        return static_cast<std::uint32_t>(points.size() - 1);
    }

    void triangle(std::uint32_t a, std::uint32_t b, std::uint32_t c)
    {
        triangles.insert(triangles.end(), {a, b, c});
    }

    void quad(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d)
    {
        triangle(a, b, c);
        triangle(a, c, d);
    }

    // Все треугольники против часовой стрелки: так задумано у каждого вида,
    // а перевёрнутый (вырожденная ломаная стены) разворачивается.
    void orient()
    {
        for (std::size_t i = 0; i < triangles.size(); i += MeshData::kTriangleCorners) {
            const Vec2 ab = points[triangles[i + 1]] - points[triangles[i]];
            const Vec2 ac = points[triangles[i + 2]] - points[triangles[i]];
            if (ab.x * ac.y - ab.y * ac.x < 0.0f) {
                std::swap(triangles[i + 1], triangles[i + 2]);
            }
        }
    }
};

// Оси выдавливания: точка профиля (a, b) на глубине c - это along_a * a +
// along_b * b + along_c * c; cross(along_a, along_b) = along_c.
struct Axes {
    Vec3 a;
    Vec3 b;
    Vec3 c;
};

constexpr Axes kAxesXY{{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
// Профиль на плоскости земли (x, z), выдавливание вверх.
constexpr Axes kAxesXZ{{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}};
// Профиль в плоскости (z, y), выдавливание вдоль -X (cross(z, y) = -x).
constexpr Axes kAxesZY{{0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}};

// Собирает меш гранями: у каждой грани свои вершины с её нормалью и UV в
// метрах по её плоскости.
class MeshBuilder {
public:
    // Выпуклый многоугольник corners против часовой стрелки снаружи.
    void face(const std::vector<Vec3>& corners)
    {
        const Vec3 normal = glm::normalize(glm::cross(corners[1] - corners[0], corners[2] - corners[0]));
        const auto [u, v] = faceAxes(normal);
        const auto first = static_cast<std::uint32_t>(m_mesh.vertices.size());
        for (const Vec3& corner : corners) {
            m_mesh.vertices.push_back({
                .position = corner,
                .normal = normal,
                .uv0 = {glm::dot(corner, u), glm::dot(corner, v)},
                .tangent = Vec4(u, 1.0f),
            });
        }
        for (std::uint32_t i = 1; i + 1 < corners.size(); ++i) {
            m_mesh.indices.insert(m_mesh.indices.end(), {first, first + i, first + i + 1});
        }
    }

    void extrude(Profile profile, const Axes& axes, float from, float to, bool caps = true)
    {
        profile.orient();
        const auto at = [&](std::uint32_t index, float depth) {
            const Vec2& point = profile.points[index];

            return axes.a * point.x + axes.b * point.y + axes.c * depth;
        };
        // Сколько раз ребро встречается в треугольниках, по направлению.
        std::map<std::pair<std::uint32_t, std::uint32_t>, int> edges;
        for (std::size_t i = 0; i < profile.triangles.size(); i += MeshData::kTriangleCorners) {
            const std::uint32_t corner[] = {profile.triangles[i], profile.triangles[i + 1], profile.triangles[i + 2]};
            if (caps) {
                face({at(corner[0], to), at(corner[1], to), at(corner[2], to)});
                face({at(corner[0], from), at(corner[2], from), at(corner[1], from)});
            }
            for (int k = 0; k < 3; ++k) {
                ++edges[{corner[k], corner[(k + 1) % 3]}];
            }
        }
        for (const auto& [edge, count] : edges) {
            // Граничное ребро - то, у которого нет встречного.
            if (edges.contains({edge.second, edge.first})) {
                continue;
            }
            face({at(edge.first, from), at(edge.second, from), at(edge.second, to), at(edge.first, to)});
        }
    }

    MeshData finish()
    {
        finishSingleMaterial(m_mesh);

        return std::move(m_mesh);
    }

private:
    // Оси UV на плоскости грани: u - по горизонтали, v - вверх по грани;
    // у горизонтальной грани u вдоль X. Так клетки одной плоскости совпадают
    // на соседних гранях, а картинка не зеркальна (cross(u, v) = normal).
    static std::pair<Vec3, Vec3> faceAxes(const Vec3& normal)
    {
        constexpr float kHorizontal = 0.999f;
        Vec3 u = std::abs(normal.y) > kHorizontal ? Vec3(1.0f, 0.0f, 0.0f)
                                                  : glm::normalize(glm::cross(math::kWorldUp, normal));
        const Vec3 v = glm::cross(normal, u);

        return {u, v};
    }

    MeshData m_mesh;
};

// Прямоугольник профиля от (a0, b0) до (a1, b1).
Profile rectangle(float a0, float b0, float a1, float b1)
{
    Profile profile;
    profile.quad(profile.add({a0, b0}), profile.add({a1, b0}), profile.add({a1, b1}), profile.add({a0, b1}));

    return profile;
}

MeshData box(const Vec3& size)
{
    MeshBuilder builder;
    builder.extrude(rectangle(-size.x * 0.5f, 0.0f, size.x * 0.5f, size.y), kAxesXY, -size.z * 0.5f, size.z * 0.5f);

    return builder.finish();
}

// Скат: в профиле (z, y) треугольник от низа спереди до верха сзади.
MeshData ramp(const Vec3& size)
{
    Profile profile;
    const float front = -size.z * 0.5f;
    const float back = size.z * 0.5f;
    profile.triangle(profile.add({front, 0.0f}), profile.add({back, 0.0f}), profile.add({back, size.y}));
    MeshBuilder builder;
    builder.extrude(profile, kAxesZY, -size.x * 0.5f, size.x * 0.5f);

    return builder.finish();
}

// Прямой угол у (-x, -z), катеты вдоль +X и +Z.
MeshData wedge(const Vec3& size)
{
    Profile profile;
    const float left = -size.x * 0.5f;
    const float near = size.z * 0.5f;
    profile.triangle(profile.add({left, near}), profile.add({-left, near}), profile.add({left, -near}));
    MeshBuilder builder;
    builder.extrude(profile, kAxesXZ, 0.0f, size.y);

    return builder.finish();
}

// Профиль ступеней (z, y) столбцами: у столбца i левый край разбит на
// высоте предыдущей ступени, поэтому стыки соседних столбцов без Т-образных
// вершин.
MeshData stairs(const Vec3& size, int steps, bool closedSides)
{
    const float rise = size.y / static_cast<float>(steps);
    const float run = size.z / static_cast<float>(steps);
    const float front = -size.z * 0.5f;
    Profile profile;
    std::vector<std::uint32_t> bottom;
    std::vector<std::uint32_t> top;
    for (int i = 0; i <= steps; ++i) {
        const float z = front + run * static_cast<float>(i);
        bottom.push_back(profile.add({z, 0.0f}));
        top.push_back(profile.add({z, rise * static_cast<float>(i)}));
    }
    for (int i = 0; i < steps; ++i) {
        const float z = front + run * static_cast<float>(i);
        const float height = rise * static_cast<float>(i + 1);
        const std::uint32_t topLeft = profile.add({z, height});
        const std::uint32_t topRight = top[i + 1];
        // Столбец: низ, правый край, верх, левый край с изломом на top[i].
        profile.triangle(bottom[i + 1], topRight, topLeft);
        if (i > 0) {
            profile.triangle(bottom[i + 1], topLeft, top[i]);
            profile.triangle(bottom[i + 1], top[i], bottom[i]);
        } else {
            profile.triangle(bottom[i + 1], topLeft, bottom[i]);
        }
    }
    MeshBuilder builder;
    builder.extrude(profile, kAxesZY, -size.x * 0.5f, size.x * 0.5f, closedSides);

    return builder.finish();
}

MeshData cylinder(float radius, float height, int segments)
{
    Profile profile;
    const std::uint32_t center = profile.add({0.0f, 0.0f});
    std::vector<std::uint32_t> ring;
    for (int i = 0; i < segments; ++i) {
        const float angle = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(segments);
        ring.push_back(profile.add({radius * std::cos(angle), radius * std::sin(angle)}));
    }
    for (int i = 0; i < segments; ++i) {
        profile.triangle(center, ring[i], ring[(i + 1) % segments]);
    }
    MeshBuilder builder;
    builder.extrude(profile, kAxesXZ, 0.0f, height);

    return builder.finish();
}

// Профиль (x, y): столбы до начала дуги и лучи от середины дуги к краям
// стены. Лучи через углы стены добавлены, чтобы четырёхугольник между
// соседними лучами не срезал угол.
MeshData arch(const Vec3& size, float thickness, int segments)
{
    const float halfWidth = size.x * 0.5f;
    const float radius = std::max(halfWidth - thickness, kMinBlockoutSize);
    const float springLine = std::max(size.y - thickness - radius, 0.0f);
    const float top = std::max(size.y, springLine + radius + kMinBlockoutSize);
    const Vec2 center(0.0f, springLine);
    std::vector<float> angles;
    for (int i = 0; i <= segments; ++i) {
        angles.push_back(glm::pi<float>() * (1.0f - static_cast<float>(i) / static_cast<float>(segments)));
    }
    const float corner = std::atan2(top - springLine, halfWidth);
    angles.push_back(corner);
    angles.push_back(glm::pi<float>() - corner);
    std::ranges::sort(angles, std::greater<>());
    angles.erase(std::unique(angles.begin(), angles.end()), angles.end());

    Profile profile;
    const auto outer = [&](float angle) {
        const Vec2 direction(std::cos(angle), std::sin(angle));
        // Луч до ближайшей стороны: боковой или верха.
        const float toSide = std::abs(direction.x) > 0.0f ? halfWidth / std::abs(direction.x) : top;
        const float toTop = direction.y > 0.0f ? (top - springLine) / direction.y : toSide;

        return center + direction * std::min(toSide, toTop);
    };
    std::vector<std::uint32_t> inner;
    std::vector<std::uint32_t> edge;
    for (const float angle : angles) {
        inner.push_back(profile.add(center + Vec2(std::cos(angle), std::sin(angle)) * radius));
        edge.push_back(profile.add(outer(angle)));
    }
    for (std::size_t i = 0; i + 1 < angles.size(); ++i) {
        profile.quad(inner[i], edge[i], edge[i + 1], inner[i + 1]);
    }
    if (springLine > 0.0f) {
        // Столбы делят с лучами точки на линии начала дуги.
        profile.quad(profile.add({-halfWidth, 0.0f}), profile.add({-radius, 0.0f}), inner.front(), edge.front());
        profile.quad(profile.add({radius, 0.0f}), profile.add({halfWidth, 0.0f}), edge.back(), inner.back());
    }
    MeshBuilder builder;
    builder.extrude(profile, kAxesXY, -size.z * 0.5f, size.z * 0.5f);

    return builder.finish();
}

// Профиль (x, y): сетка 3 x 3 по краям проёма без средней клетки. Пустые
// полосы (проём до пола) пропускаются; точки сетки общие, поэтому без
// Т-образных стыков.
MeshData doorway(const Vec3& size, Vec2 opening, Vec2 offset)
{
    const float halfWidth = size.x * 0.5f;
    opening.x = std::clamp(opening.x, kMinBlockoutSize, size.x - 2.0f * kMinBlockoutSize);
    const float left = std::clamp(
        offset.x - opening.x * 0.5f,
        -halfWidth + kMinBlockoutSize,
        halfWidth - kMinBlockoutSize - opening.x
    );
    const float bottom = std::clamp(offset.y, 0.0f, size.y - 2.0f * kMinBlockoutSize);
    const float topEdge = std::clamp(bottom + opening.y, bottom + kMinBlockoutSize, size.y - kMinBlockoutSize);
    const float xs[] = {-halfWidth, left, left + opening.x, halfWidth};
    const float ys[] = {0.0f, bottom, topEdge, size.y};
    Profile profile;
    std::uint32_t grid[4][4];
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            grid[i][j] = profile.add({xs[i], ys[j]});
        }
    }
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            const bool hole = i == 1 && j == 1;
            if (!hole && ys[j + 1] > ys[j]) {
                profile.quad(grid[i][j], grid[i + 1][j], grid[i + 1][j + 1], grid[i][j + 1]);
            }
        }
    }
    MeshBuilder builder;
    builder.extrude(profile, kAxesXY, -size.z * 0.5f, size.z * 0.5f);

    return builder.finish();
}

// Точка пересечения прямых p + t * a и q + s * b; nullopt - параллельны.
std::optional<Vec2> intersect(const Vec2& p, const Vec2& a, const Vec2& q, const Vec2& b)
{
    const float denominator = a.x * b.y - a.y * b.x;
    if (std::abs(denominator) < math::kEpsilon) {
        return std::nullopt;
    }
    const Vec2 delta = q - p;

    return p + a * ((delta.x * b.y - delta.y * b.x) / denominator);
}

// Ломаная толщиной thickness: по точке слева и справа от каждой вершины на
// стыке смещённых сторон (срез под углом), четырёхугольник на отрезок.
// Профиль на плоскости земли: (x, z) точек как (a, -b) осей kAxesXZ.
MeshData wall(const std::vector<Vec2>& points, float height, float thickness, bool closed)
{
    std::vector<Vec2> path;
    for (const Vec2& point : points) {
        if (path.empty() || glm::length(point - path.back()) > kMinBlockoutSize) {
            path.push_back(point);
        }
    }
    if (closed && path.size() > 2 && glm::length(path.front() - path.back()) <= kMinBlockoutSize) {
        path.pop_back();
    }
    closed = closed && path.size() > 2;
    if (path.size() < 2) {
        return box(Vec3(thickness, height, thickness));
    }
    // Точки ломаной в осях профиля: z земли идёт против b.
    for (Vec2& point : path) {
        point.y = -point.y;
    }
    const std::size_t count = path.size();
    const auto direction = [&](std::size_t from) {
        return glm::normalize(path[(from + 1) % count] - path[from]);
    };
    const float half = thickness * 0.5f;
    Profile profile;
    std::vector<std::uint32_t> left;
    std::vector<std::uint32_t> right;
    for (std::size_t i = 0; i < count; ++i) {
        const bool hasBefore = closed || i > 0;
        const bool hasAfter = closed || i + 1 < count;
        const Vec2 after = hasAfter ? direction(i) : direction(i - 1);
        const Vec2 before = hasBefore ? direction((i + count - 1) % count) : after;
        const Vec2 normalAfter(-after.y, after.x);
        const Vec2 normalBefore(-before.y, before.x);
        Vec2 offset = normalAfter * half;
        if (const auto miter = intersect(path[i] + normalBefore * half, before, path[i] + normalAfter * half, after)) {
            offset = *miter - path[i];
        }
        left.push_back(profile.add(path[i] + offset));
        right.push_back(profile.add(path[i] - offset));
    }
    const std::size_t segments = closed ? count : count - 1;
    for (std::size_t i = 0; i < segments; ++i) {
        const std::size_t next = (i + 1) % count;
        profile.quad(right[i], right[next], left[next], left[i]);
    }
    MeshBuilder builder;
    builder.extrude(profile, kAxesXZ, 0.0f, height);

    return builder.finish();
}

} // namespace

MeshData buildBlockoutMesh(const BlockoutShape& shape)
{
    MeshData mesh;
    switch (shape.kind()) {
    case BlockoutKind::Box: mesh = box(shape.size()); break;
    case BlockoutKind::Ramp: mesh = ramp(shape.size()); break;
    case BlockoutKind::Wedge: mesh = wedge(shape.size()); break;
    case BlockoutKind::Stairs: mesh = stairs(shape.size(), shape.steps(), shape.closedSides()); break;
    case BlockoutKind::Cylinder: mesh = cylinder(shape.radius(), shape.height(), shape.segments()); break;
    case BlockoutKind::Arch: mesh = arch(shape.size(), shape.thickness(), shape.segments()); break;
    case BlockoutKind::Doorway: mesh = doorway(shape.size(), shape.openingSize(), shape.openingOffset()); break;
    case BlockoutKind::Wall: mesh = wall(shape.points(), shape.height(), shape.thickness(), shape.closed()); break;
    }
    if (shape.pivot() == BlockoutPivot::Center) {
        const float middle = (mesh.bounds.min.y + mesh.bounds.max.y) * 0.5f;
        for (Vertex& vertex : mesh.vertices) {
            vertex.position.y -= middle;
        }
        mesh.bounds = computeBounds(mesh.vertices);
    }

    return mesh;
}

} // namespace yqlora
