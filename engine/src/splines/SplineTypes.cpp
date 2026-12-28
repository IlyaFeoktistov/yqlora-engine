#include "yqlora/splines/SplineTypes.hpp"

#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/splines/Spline.hpp"

namespace yqlora {

void registerSplineTypes(TypeRegistry& registry)
{
    registry.registerComponent<Spline>()
        .category(std::string(categories::kSplines))
        .requiresNode<Node3D>()
        .property("points", &Spline::points, &Spline::setPoints)
        .property("closed", &Spline::closed, &Spline::setClosed);
}

} // namespace yqlora
