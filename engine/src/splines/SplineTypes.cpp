#include "yqlora/splines/SplineTypes.hpp"

#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/splines/Spline.hpp"
#include "yqlora/splines/SplineMesh.hpp"
#include "yqlora/splines/SplineScatter.hpp"

namespace yqlora {

void registerSplineTypes(TypeRegistry& registry)
{
    registry.registerComponent<Spline>()
        .category(std::string(categories::kSplines))
        .guide(std::string(guides::kSplines))
        .requiresNode<Node3D>()
        .property("points", &Spline::points, &Spline::setPoints)
        .property("closed", &Spline::closed, &Spline::setClosed);
    registry.registerComponent<SplineMesh>()
        .category(std::string(categories::kSplines))
        .guide(std::string(guides::kSplines))
        .requiresNode<Node3D>()
        .requiresComponent<Spline>()
        .requiresComponent<MeshRenderer>()
        .property("sourceMesh", &SplineMesh::sourceMesh, &SplineMesh::setSourceMesh)
        .resource(MeshData::kResourceKind)
        .property("scale", &SplineMesh::scale, &SplineMesh::setScale)
        .property("mode", &SplineMesh::mode, &SplineMesh::setMode);
    registry.registerComponent<SplineScatter>()
        .category(std::string(categories::kSplines))
        .guide(std::string(guides::kSplines))
        .requiresNode<Node3D>()
        .requiresComponent<Spline>()
        .property("prefab", &SplineScatter::prefab, &SplineScatter::setPrefab)
        .property("spacing", &SplineScatter::spacing, &SplineScatter::setSpacing)
        .min(kMinScatterSpacing)
        .property("startOffset", &SplineScatter::startOffset, &SplineScatter::setStartOffset)
        .min(0.0f)
        .property("alignToCurve", &SplineScatter::alignToCurve, &SplineScatter::setAlignToCurve)
        .property("randomOffset", &SplineScatter::randomOffset, &SplineScatter::setRandomOffset)
        .property("randomYawDegrees", &SplineScatter::randomYawDegrees, &SplineScatter::setRandomYawDegrees)
        .range(0.0f, 180.0f)
        .property("seed", &SplineScatter::seed, &SplineScatter::setSeed);
}

} // namespace yqlora
