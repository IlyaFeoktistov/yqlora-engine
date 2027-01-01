#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/physics/ClothMesh.hpp"
#include "yqlora/physics/SoftBodyPlan.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <tuple>

namespace yqlora {

// Привязки мешей отрисовки к мешам симуляции (ClothBinding), общие для
// миров одних служб: привязка считается один раз на пару ревизий мешей, а
// не при каждой постройке ткани и не в каждой сцене.
class YQLORA_API ClothBindingCache {
public:
    std::shared_ptr<const ClothBinding> binding(
        const SoftSource& render,
        const MeshData& renderMesh,
        const SoftSource& sim,
        const ClothMesh& simMesh
    );

    // Сколько привязок посчитано (тесты).
    std::uint64_t computed() const
    {
        return m_computed;
    }

private:
    using Key = std::tuple<ResourceId, std::uint64_t, ResourceId, std::uint64_t>;

    std::map<Key, std::shared_ptr<const ClothBinding>> m_bindings;
    std::uint64_t m_computed = 0;
};

} // namespace yqlora
