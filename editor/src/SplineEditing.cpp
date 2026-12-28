#include "yqlora/editor/SplineEditing.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/editor/Snapping.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/splines/Spline.hpp"

#include <vector>

namespace yqlora::editor {

namespace {

// Новый сплайн: 4 м прямо и поворот направо, метры.
const std::vector<SplinePoint> kNewSplinePoints{
    {.position = {0.0f, 0.0f, 0.0f}},
    {.position = {0.0f, 0.0f, -4.0f}},
    {.position = {4.0f, 0.0f, -8.0f}},
};

} // namespace

Node3D* createSpline(EditorSession& session, const SnapSettings& snap)
{
    Scene& scene = session.scene();
    scene.updateTransforms();
    auto node = std::make_unique<Node3D>();
    node->setName(std::string(Spline::staticTypeName()));
    node->addComponent<Spline>().setPoints(kNewSplinePoints);
    const Vec3 point = dropPoint(scene, session.viewRay(), snap);
    const auto* parent = dynamic_cast<const Node3D*>(scene.root());
    node->transform().setPosition(parent ? parent->toLocal(point) : point);

    return dynamic_cast<Node3D*>(session.editing().addBranch(std::move(node), nullptr));
}

std::size_t insertPointOnCurve(Spline& spline, float distance)
{
    std::vector<SplinePoint> points = spline.points();
    if (spline.segmentCount() == 0) {
        return points.size();
    }
    const SplineLocation at = spline.locationAt(distance);
    const std::size_t a = at.segment;
    const std::size_t b = (at.segment + 1) % points.size();
    const Vec3 outA = spline.outTangentOf(a);
    const Vec3 inB = spline.inTangentOf(b);
    const Vec3 inA = spline.inTangentOf(a);
    const Vec3 outB = spline.outTangentOf(b);
    const Vec3 position = spline.localPointOn(a, at.s);
    const Vec3 derivative = math::hermiteDerivative(points[a].position, outA, points[b].position, inB, at.s);
    // Половины отрезка - свои отрезки с долей от 0 до 1: касательные (изменение
    // на отрезок) уменьшаются в долю своей половины.
    points[a].tangent = SplineTangent::Free;
    points[a].inTangent = inA;
    points[a].outTangent = outA * at.s;
    points[b].tangent = SplineTangent::Free;
    points[b].inTangent = inB * (1.0f - at.s);
    points[b].outTangent = outB;
    const SplinePoint inserted{
        .position = position,
        .tangent = SplineTangent::Free,
        .inTangent = derivative * at.s,
        .outTangent = derivative * (1.0f - at.s),
        .roll = points[a].roll + (points[b].roll - points[a].roll) * at.s,
    };
    const std::size_t index = a + 1;
    points.insert(points.begin() + static_cast<std::ptrdiff_t>(index), inserted);
    spline.setPoints(std::move(points));

    return index;
}

void setPointTangent(Spline& spline, std::size_t index, const Vec3& outTangent, bool separate)
{
    std::vector<SplinePoint> points = spline.points();
    if (index >= points.size()) {
        return;
    }
    SplinePoint& point = points[index];
    if (point.tangent != SplineTangent::Free) {
        point.inTangent = spline.inTangentOf(index);
    }
    point.tangent = SplineTangent::Free;
    point.outTangent = outTangent;
    if (!separate) {
        point.inTangent = outTangent;
    }
    spline.setPoints(std::move(points));
}

} // namespace yqlora::editor
