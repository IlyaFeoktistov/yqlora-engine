#include "yqlora/render/FrameBuilder.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/render/FrameExtract.hpp"
#include "yqlora/render/FrameMaterials.hpp"
#include "yqlora/render/GraphicsSettings.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>
#include <vector>

namespace yqlora {

namespace {

bool directional(const LightData& light)
{
    return light.kind == LightKind::Directional;
}

} // namespace

FrameData extractFrame(const Scene& scene, float aspect, const Scene* lighting)
{
    FrameData frame;
    frame.time = static_cast<float>(scene.time().elapsed());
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
        const bool own = render->environment() != nullptr;
        frame.environment = extractEnvironment(own || !fallback ? *render : *fallback, materials);
    }
    if (!frame.views.empty()) {
        const PostProcessEffects& effects = frame.views.front().postProcess;
        frame.postProcessTextures = {
            .lensDirt = materials.texture(effects.lensDirt.texture.id, DefaultTexture::Black),
            .starburst = materials.texture(effects.lensFlare.starburst.id, DefaultTexture::Black),
        };
    }
    extractDrawItems(scene, materials, frame);
    extractParticles(scene, materials, frame);

    return frame;
}

} // namespace yqlora
