#include "yqlora/render/FrameBuilder.hpp"

#include "yqlora/debug/Profiler.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/render/ColorLut.hpp"
#include "yqlora/render/DecalGrid.hpp"
#include "yqlora/render/DecalSystem.hpp"
#include "yqlora/render/FrameExtract.hpp"
#include "yqlora/render/FrameMaterials.hpp"
#include "yqlora/render/GraphicsSettings.hpp"
#include "yqlora/render/PostProcessSystem.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/wind/WindSystem.hpp"

#include <algorithm>
#include <vector>

namespace yqlora {

namespace {

bool directional(const LightData& light)
{
    return light.kind == LightKind::Directional;
}

} // namespace

FrameData extractFrame(const Scene& scene, float aspect, const Scene* lighting, std::optional<CameraData> viewer)
{
    YQLORA_PROFILE_ZONE("Extract frame");
    FrameData frame;
    frame.time = static_cast<float>(scene.time().elapsed());
    frame.unscaledTime = static_cast<float>(scene.time().unscaledElapsed());
    frame.previousTime = static_cast<float>(scene.time().elapsed() - scene.time().delta());
    frame.deltaTime = scene.time().unscaledDelta();
    FrameMaterials materials(scene.services().resources(), frame);
    const GraphicsSettings& graphics = graphicsSettingsOf(scene.services());
    const GraphicsChoice& choice = scene.services().graphics();
    frame.shadows = shadowSettings(graphics, choice);
    frame.renderScale = choice.renderScale(graphics);
    frame.sharpness = choice.sharpness(graphics);
    const RenderSystem* fallback = lighting ? lighting->system<RenderSystem>() : nullptr;
    if (const RenderSystem* render = scene.system<RenderSystem>()) {
        frame.views = extractViews(*render, aspect);
        // Ближайшие источники и тени - к первой камере: она рисуется первой и обычно главная.
        const Vec3 camera = frame.views.empty() ? Vec3(0.0f) : frame.views.front().camera.position;
        frame.lights = extractLights(*render, camera);
        if (fallback && std::ranges::none_of(frame.lights, directional)) {
            // Направленные идут первыми (солнце - самым первым), как у extractLights.
            std::vector<LightData> lights = extractLights(*fallback, camera);
            std::erase_if(lights, [](const LightData& light) {
                return !directional(light);
            });
            frame.lights.insert(frame.lights.begin(), lights.begin(), lights.end());
        }
        extractShadowTiles(*render, camera, frame);
        frame.gi = extractGi(*render, camera);
        frame.decals = extractDecals(*render, scene.system<DecalSystem>(), materials, camera);
        const bool own = render->environment() != nullptr;
        frame.environment = extractEnvironment(own || !fallback ? *render : *fallback, materials);
    }
    if (!frame.views.empty()) {
        const PostProcessEffects& effects = frame.views.front().postProcess;
        frame.postProcessTextures = {
            .lensDirt = materials.texture(effects.lensDirt.texture.id, DefaultTexture::Black),
            .starburst = materials.texture(effects.lensFlare.starburst.id, DefaultTexture::Black),
        };
        for (const PostProcessEffect& effect : effects.custom) {
            const std::optional<std::size_t> material = materials.post(effect.material.id);
            if (material && effect.intensity > 0.0f) {
                frame.postEffects.push_back({*material, effect.point, effect.order, effect.intensity});
            }
        }
        std::ranges::stable_sort(frame.postEffects, {}, &FramePostEffect::order);
        if (const ResourceId lut = effects.colorGrading.lut.id; lut != 0) {
            const LoadedData<ColorLutData> loaded = scene.services().resources().get<ColorLutData>(lut);
            frame.postProcessTextures.colorLut = {lut, loaded.revision, loaded.data};
        }
    }
    if (const PostProcessSystem* post = scene.system<PostProcessSystem>()) {
        frame.fogVolumes = extractFogVolumes(*post, frame.time);
    }
    if (!viewer && !frame.views.empty()) {
        viewer = frame.views.front().camera;
    }
    if (const WindSystem* wind = scene.system<WindSystem>()) {
        frame.windZones = extractWind(*wind, viewer ? viewer->position : Vec3(0.0f));
    }
    {
        YQLORA_PROFILE_ZONE("Extract meshes");
        extractDrawItems(scene, materials, viewer ? &*viewer : nullptr, graphics.lodDistanceScale, frame);
    }
    {
        YQLORA_PROFILE_ZONE("Extract foliage");
        extractFoliage(scene, materials, viewer ? &*viewer : nullptr, graphics.lodDistanceScale, frame);
    }
    if (const DecalSystem* decals = scene.system<DecalSystem>()) {
        decals->gridCache().assign(frame);
    } else {
        buildDecalGrid(frame);
    }
    {
        YQLORA_PROFILE_ZONE("Extract particles");
        extractParticles(scene, materials, frame);
    }
    {
        YQLORA_PROFILE_ZONE("Extract terrains");
        extractTerrains(scene, materials, viewer ? viewer->position : Vec3(0.0f), frame);
    }

    return frame;
}

} // namespace yqlora
