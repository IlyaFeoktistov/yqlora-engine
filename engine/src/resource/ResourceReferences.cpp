#include "yqlora/resource/ResourceReferences.hpp"

#include "yqlora/foliage/FoliageFile.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <variant>

namespace yqlora {

void ResourceReferences::add(std::string_view kind, ReferenceFinder finder)
{
    m_finders[kind] = finder;
}

ReferenceFinder ResourceReferences::find(std::string_view kind) const
{
    const auto found = m_finders.find(kind);

    return found != m_finders.end() ? found->second : nullptr;
}

void addEngineResourceReferences(ResourceReferences& references)
{
    references.add(kinds::kScene, sceneReferences);
    references.add(kinds::kPrefab, prefabReferences);
    references.add(kinds::kMaterial, materialReferences);
    references.add(kinds::kTheme, themeReferences);
    references.add(kinds::kFont, fontReferences);
    references.add(kinds::kParticleEffect, particleEffectReferences);
    references.add(kinds::kAnimation, animationReferences);
    references.add(kinds::kBehaviorTree, behaviorTreeReferences);
    references.add(kinds::kFoliage, foliageReferences);
    references.add(kinds::kTerrain, terrainReferences);
    references.add(kinds::kTerrainLayer, terrainLayerReferences);
}

void collectResourceIds(const PropertyValue& value, std::vector<ResourceId>& out)
{
    if (const auto* resource = std::get_if<ResourceRef>(&value)) {
        out.push_back(resource->id);
    } else if (const auto* list = std::get_if<ListValue>(&value)) {
        for (const PropertyValue& item : list->items) {
            collectResourceIds(item, out);
        }
    } else if (const auto* record = std::get_if<RecordValue>(&value)) {
        for (const PropertyValue& field : record->fields) {
            collectResourceIds(field, out);
        }
    }
}

} // namespace yqlora
