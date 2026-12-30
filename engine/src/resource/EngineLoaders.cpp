#include "yqlora/resource/EngineLoaders.hpp"

#include "yqlora/ai/BehaviorTreeFile.hpp"
#include "yqlora/animation/AnimationFile.hpp"
#include "yqlora/audio/AcousticProbeData.hpp"
#include "yqlora/audio/AudioClipLoader.hpp"
#include "yqlora/foliage/FoliageFile.hpp"
#include "yqlora/i18n/TranslationFile.hpp"
#include "yqlora/material/MaterialLoader.hpp"
#include "yqlora/navigation/NavigationMeshData.hpp"
#include "yqlora/noise/NoiseFile.hpp"
#include "yqlora/noise/NoiseTexture.hpp"
#include "yqlora/particles/ParticleEffectFile.hpp"
#include "yqlora/physics/PhysicsMaterialLoader.hpp"
#include "yqlora/render/ColorLut.hpp"
#include "yqlora/render/ImpostorData.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/resource/SourceFormats.hpp"
#include "yqlora/scene/Prefab.hpp"
#include "yqlora/scene/SceneFileLoader.hpp"
#include "yqlora/scene/SceneSerializer.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainLayerFile.hpp"
#include "yqlora/text/FontLoader.hpp"
#include "yqlora/ui/ThemeFile.hpp"

#include <memory>

namespace yqlora {

void addEngineLoaders(ResourceCache& cache)
{
    cache.addLoader(std::make_unique<MaterialLoader>());
    cache.addLoader(std::make_unique<PhysicsMaterialLoader>());
    cache.addLoader(std::make_unique<FontLoader>());
    cache.addLoader(std::make_unique<ThemeLoader>());
    cache.addLoader(std::make_unique<TranslationLoader>());
    cache.addLoader(std::make_unique<ParticleEffectLoader>());
    cache.addLoader(std::make_unique<AnimationLoader>());
    cache.addLoader(std::make_unique<AudioClipLoader>());
    cache.addLoader(std::make_unique<AcousticProbeLoader>());
    cache.addLoader(std::make_unique<NavigationMeshLoader>());
    cache.addLoader(std::make_unique<BehaviorTreeLoader>());
    cache.addLoader(std::make_unique<ColorLutLoader>());
    cache.addLoader(std::make_unique<TerrainLoader>());
    cache.addLoader(std::make_unique<TerrainLayerLoader>());
    cache.addLoader(std::make_unique<ImpostorLoader>());
    cache.addLoader(std::make_unique<FoliageLoader>());
    cache.addLoader(std::make_unique<NoiseLoader>());
    cache.addLoader(std::make_unique<NoiseTextureLoader>());
    cache.addLoader(std::make_unique<SceneFileLoader>(SceneSerializer::fileExtension(), kinds::kScene));
    cache.addLoader(std::make_unique<SceneFileLoader>(kPrefabFileExtension, kinds::kPrefab));
    for (const SourceFormat* format : {&gltfSourceFormat(), &imageSourceFormat(), &shaderSourceFormat()}) {
        cache.addLoader(std::make_unique<CookedOnlyLoader>(*format));
    }
}

} // namespace yqlora
