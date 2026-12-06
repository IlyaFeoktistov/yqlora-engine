#include "yqlora/blockout/BlockoutTypes.hpp"

#include "yqlora/blockout/BlockoutShape.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/scene/Node3D.hpp"

namespace yqlora {

void registerBlockoutTypes(TypeRegistry& registry)
{
    // Поля, которые есть у видов фигуры, - по именам видов.
    const std::vector<std::string> sized{"Box", "Ramp", "Wedge", "Stairs", "Arch", "Doorway"};
    registry.registerComponent<BlockoutShape>()
        .category(std::string(categories::kBlockout))
        .guide(std::string(guides::kBlockout))
        .requiresNode<Node3D>()
        .requiresComponent<MeshRenderer>()
        .property("kind", &BlockoutShape::kind, &BlockoutShape::setKind)
        .property("pivot", &BlockoutShape::pivot, &BlockoutShape::setPivot)
        .property("size", &BlockoutShape::size, &BlockoutShape::setSize)
        .shownWhen("kind", sized)
        .property("steps", &BlockoutShape::steps, &BlockoutShape::setSteps)
        .min(1.0f)
        .shownWhen("kind", {"Stairs"})
        .property("closedSides", &BlockoutShape::closedSides, &BlockoutShape::setClosedSides)
        .shownWhen("kind", {"Stairs"})
        .property("radius", &BlockoutShape::radius, &BlockoutShape::setRadius)
        .min(kMinBlockoutSize)
        .shownWhen("kind", {"Cylinder"})
        .property("height", &BlockoutShape::height, &BlockoutShape::setHeight)
        .min(kMinBlockoutSize)
        .shownWhen("kind", {"Cylinder", "Wall"})
        .property("segments", &BlockoutShape::segments, &BlockoutShape::setSegments)
        .min(static_cast<float>(kMinBlockoutSegments))
        .shownWhen("kind", {"Cylinder", "Arch"})
        .property("thickness", &BlockoutShape::thickness, &BlockoutShape::setThickness)
        .min(kMinBlockoutSize)
        .shownWhen("kind", {"Arch", "Wall"})
        .property("openingSize", &BlockoutShape::openingSize, &BlockoutShape::setOpeningSize)
        .shownWhen("kind", {"Doorway"})
        .property("openingOffset", &BlockoutShape::openingOffset, &BlockoutShape::setOpeningOffset)
        .shownWhen("kind", {"Doorway"})
        .property("points", &BlockoutShape::points, &BlockoutShape::setPoints)
        .shownWhen("kind", {"Wall"})
        .property("closed", &BlockoutShape::closed, &BlockoutShape::setClosed)
        .shownWhen("kind", {"Wall"})
        .method("stepHeight", &BlockoutShape::stepHeight)
        .method("boundsMin", &BlockoutShape::boundsMin)
        .method("boundsMax", &BlockoutShape::boundsMax)
        .method("mesh", &BlockoutShape::mesh);
}

} // namespace yqlora
