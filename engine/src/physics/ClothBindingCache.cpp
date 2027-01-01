#include "yqlora/physics/ClothBindingCache.hpp"

#include <iterator>

namespace yqlora {

std::shared_ptr<const ClothBinding> ClothBindingCache::binding(
    const SoftSource& render,
    const MeshData& renderMesh,
    const SoftSource& sim,
    const ClothMesh& simMesh
)
{
    const Key key{render.id, render.revision, sim.id, sim.revision};
    if (const auto found = m_bindings.find(key); found != m_bindings.end()) {
        return found->second;
    }
    // Привязки прежних ревизий этой пары больше не нужны.
    std::erase_if(m_bindings, [&](const auto& item) {
        return std::get<0>(item.first) == render.id && std::get<2>(item.first) == sim.id;
    });
    ++m_computed;
    auto made = std::make_shared<const ClothBinding>(bindClothMesh(simMesh, renderMesh));
    m_bindings.emplace(key, made);

    return made;
}

} // namespace yqlora
