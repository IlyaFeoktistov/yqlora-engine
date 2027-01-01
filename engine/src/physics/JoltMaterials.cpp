// Jolt.h - первым: остальные заголовки Jolt на него опираются.
#include <Jolt/Jolt.h>

#include "yqlora/physics/JoltMaterials.hpp"

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Collision/Shape/CompoundShape.h>
#include <Jolt/Physics/Collision/Shape/DecoratedShape.h>
#include <Jolt/Physics/SoftBody/SoftBodyMotionProperties.h>

namespace yqlora {

namespace {

const JoltPhysicsMaterial& ourMaterial(const JPH::PhysicsMaterial* material)
{
    return *static_cast<const JoltPhysicsMaterial*>(material);
}

// Материал фигуры без части: первая выпуклая фигура в глубину. У сетки и
// карты высот номер треугольника нужен, без него - материал по умолчанию.
const JPH::PhysicsMaterial* wholeMaterialOf(const JPH::Shape& shape)
{
    switch (shape.GetType()) {
    case JPH::EShapeType::Convex: return shape.GetMaterial(JPH::SubShapeID());
    case JPH::EShapeType::Decorated:
        return wholeMaterialOf(*static_cast<const JPH::DecoratedShape&>(shape).GetInnerShape());
    case JPH::EShapeType::Compound: {
        const auto& compound = static_cast<const JPH::CompoundShape&>(shape);
        return compound.GetNumSubShapes() > 0 ? wholeMaterialOf(*compound.GetSubShape(0).mShape)
                                              : JPH::PhysicsMaterial::sDefault.GetPtr();
    }
    default: return JPH::PhysicsMaterial::sDefault.GetPtr();
    }
}

} // namespace

const JoltPhysicsMaterial& joltMaterialOf(const JPH::Body& body, const JPH::SubShapeID& part)
{
    // Касание мягкого тела Jolt сводит без частей (пустые SubShapeID), а
    // пустая часть у составной фигуры или у мягкого тела - номер за концом.
    if (!part.IsEmpty()) {
        return ourMaterial(body.GetShape()->GetMaterial(part));
    }
    if (body.IsSoftBody()) {
        const auto& soft = *static_cast<const JPH::SoftBodyMotionProperties*>(body.GetMotionProperties());
        const JPH::PhysicsMaterialList& materials = soft.GetMaterials();

        return ourMaterial(materials.empty() ? JPH::PhysicsMaterial::sDefault.GetPtr() : materials.front().GetPtr());
    }

    return ourMaterial(wholeMaterialOf(*body.GetShape()));
}

float combineJoltFriction(
    const JPH::Body& first,
    const JPH::SubShapeID& firstPart,
    const JPH::Body& second,
    const JPH::SubShapeID& secondPart
)
{
    return combinedFriction(joltMaterialOf(first, firstPart).data(), joltMaterialOf(second, secondPart).data());
}

float combineJoltRestitution(
    const JPH::Body& first,
    const JPH::SubShapeID& firstPart,
    const JPH::Body& second,
    const JPH::SubShapeID& secondPart
)
{
    return combinedRestitution(joltMaterialOf(first, firstPart).data(), joltMaterialOf(second, secondPart).data());
}

} // namespace yqlora
