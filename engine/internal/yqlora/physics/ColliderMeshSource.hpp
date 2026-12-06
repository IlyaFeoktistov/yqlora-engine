#pragma once

#include "yqlora/physics/ColliderShape.hpp"
#include "yqlora/reflection/Property.hpp"

#include <string_view>

namespace yqlora {

class Collider;

// Меш коллайдера-меша по его source: own или меш, который рисует
// MeshRenderer его узла. 0 - меша нет.
ResourceRef colliderMesh(const Collider& collider, ResourceRef own, MeshSource source);

// Почему у коллайдера с этим source нет фигуры; пусто - всё в порядке.
std::string_view colliderMeshProblem(const Collider& collider, MeshSource source);

} // namespace yqlora
