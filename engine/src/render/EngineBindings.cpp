#include "yqlora/render/EngineBindings.hpp"

#include "yqlora/render/EngineUniforms.hpp"

namespace yqlora {

namespace {

void bindBlock(
    rhi::CommandList& commands,
    const rhi::Shader& shader,
    const UniformLayout& block,
    const UniformSlice& slice
)
{
    if (slice.buffer && shader.findBinding(block.slot)) {
        setUniforms(commands, block, slice);
    }
}

void bindTexture(
    rhi::CommandList& commands,
    const rhi::Shader& shader,
    rhi::BindingSlot slot,
    const rhi::Texture* texture,
    const rhi::Sampler* sampler
)
{
    if (texture && sampler && shader.findBinding(slot)) {
        commands.setTexture(slot.set, slot.binding, *texture, *sampler);
    }
}

} // namespace

std::vector<RenderGraph::TextureId> EngineTextureIds::reads() const
{
    std::vector<RenderGraph::TextureId> result;
    for (const auto& id :
         {transmittance,   skyView,       aerialPerspective, ambientHarmonics, environmentSpecular, environmentBrdf,
          shadowCascades,  shadowAtlas,   exposure,          ambientOcclusion, volumetricFog,       cloudShape,
          cloudDetail,     clouds,        cloudShadow,       giIrradiance,     giDistance,          screenGi,
          surfaceDistance, decalTable,    decalGrid,         decalColor,       decalSurface,        decalEmission,
          terrainAlbedo,   terrainNormal, terrainMask}) {
        if (id) {
            result.push_back(*id);
        }
    }

    return result;
}

EngineResources withTextures(EngineResources resources, const RenderGraph& graph, const EngineTextureIds& ids)
{
    const auto texture = [&](const std::optional<RenderGraph::TextureId>& id) -> const rhi::Texture* {
        return id ? &graph.texture(*id) : nullptr;
    };
    resources.transmittance = texture(ids.transmittance);
    resources.skyView = texture(ids.skyView);
    resources.aerialPerspective = texture(ids.aerialPerspective);
    resources.ambientHarmonics = texture(ids.ambientHarmonics);
    resources.environmentSpecular = texture(ids.environmentSpecular);
    resources.environmentBrdf = texture(ids.environmentBrdf);
    resources.shadowCascades = texture(ids.shadowCascades);
    resources.shadowAtlas = texture(ids.shadowAtlas);
    resources.exposure = texture(ids.exposure);
    resources.ambientOcclusion = texture(ids.ambientOcclusion);
    resources.volumetricFog = texture(ids.volumetricFog);
    resources.cloudShape = texture(ids.cloudShape);
    resources.cloudDetail = texture(ids.cloudDetail);
    resources.clouds = texture(ids.clouds);
    resources.cloudShadow = texture(ids.cloudShadow);
    resources.giIrradiance = texture(ids.giIrradiance);
    resources.giDistance = texture(ids.giDistance);
    resources.screenGi = texture(ids.screenGi);
    resources.surfaceDistance = texture(ids.surfaceDistance);
    resources.decalTable = texture(ids.decalTable);
    resources.decalGrid = texture(ids.decalGrid);
    resources.decalColor = texture(ids.decalColor);
    resources.decalSurface = texture(ids.decalSurface);
    resources.decalEmission = texture(ids.decalEmission);
    resources.terrainAlbedo = texture(ids.terrainAlbedo);
    resources.terrainNormal = texture(ids.terrainNormal);
    resources.terrainMask = texture(ids.terrainMask);

    return resources;
}

void bindEngineResources(rhi::CommandList& commands, const rhi::Shader& shader, const EngineResources& resources)
{
    bindBlock(commands, shader, kFrameBlock, resources.frame);
    bindBlock(commands, shader, kAtmosphereBlock, resources.atmosphere);
    bindBlock(commands, shader, kViewBlock, resources.view);
    bindTexture(commands, shader, kTransmittanceLutSlot, resources.transmittance, resources.lutSampler);
    bindTexture(commands, shader, kSkyViewLutSlot, resources.skyView, resources.lutSampler);
    bindTexture(commands, shader, kAerialPerspectiveLutSlot, resources.aerialPerspective, resources.lutSampler);
    bindTexture(commands, shader, kAmbientHarmonicsSlot, resources.ambientHarmonics, resources.environmentSampler);
    bindTexture(
        commands,
        shader,
        kEnvironmentSpecularSlot,
        resources.environmentSpecular,
        resources.environmentSampler
    );
    bindTexture(commands, shader, kEnvironmentBrdfSlot, resources.environmentBrdf, resources.environmentSampler);
    bindBlock(commands, shader, kShadowBlock, resources.shadows);
    bindTexture(commands, shader, kShadowCascadesSlot, resources.shadowCascades, resources.shadowCompareSampler);
    bindTexture(commands, shader, kShadowCascadesDepthSlot, resources.shadowCascades, resources.shadowDepthSampler);
    bindTexture(commands, shader, kShadowAtlasSlot, resources.shadowAtlas, resources.shadowCompareSampler);
    bindTexture(commands, shader, kShadowAtlasDepthSlot, resources.shadowAtlas, resources.shadowDepthSampler);
    bindTexture(commands, shader, kExposureSlot, resources.exposure, resources.exposureSampler);
    bindTexture(commands, shader, kAmbientOcclusionSlot, resources.ambientOcclusion, resources.ambientOcclusionSampler);
    bindTexture(commands, shader, kVolumetricFogSlot, resources.volumetricFog, resources.volumetricFogSampler);
    bindTexture(commands, shader, kCloudShapeSlot, resources.cloudShape, resources.cloudNoiseSampler);
    bindTexture(commands, shader, kCloudDetailSlot, resources.cloudDetail, resources.cloudNoiseSampler);
    bindTexture(commands, shader, kCloudsSlot, resources.clouds, resources.cloudsSampler);
    bindTexture(commands, shader, kCloudShadowSlot, resources.cloudShadow, resources.cloudsSampler);
    bindTexture(commands, shader, kGiIrradianceSlot, resources.giIrradiance, resources.giSampler);
    bindTexture(commands, shader, kGiDistanceSlot, resources.giDistance, resources.giSampler);
    bindTexture(commands, shader, kScreenGiSlot, resources.screenGi, resources.screenGiSampler);
    bindTexture(commands, shader, kSurfaceDistanceSlot, resources.surfaceDistance, resources.screenGiSampler);
    bindTexture(commands, shader, kDecalTableSlot, resources.decalTable, resources.decalTableSampler);
    bindTexture(commands, shader, kDecalGridSlot, resources.decalGrid, resources.decalTableSampler);
    bindTexture(commands, shader, kDecalColorSlot, resources.decalColor, resources.decalSampler);
    bindTexture(commands, shader, kDecalSurfaceSlot, resources.decalSurface, resources.decalSampler);
    bindTexture(commands, shader, kDecalEmissionSlot, resources.decalEmission, resources.decalSampler);
    bindTexture(commands, shader, kTerrainAlbedoSlot, resources.terrainAlbedo, resources.terrainSampler);
    bindTexture(commands, shader, kTerrainNormalSlot, resources.terrainNormal, resources.terrainSampler);
    bindTexture(commands, shader, kTerrainMaskSlot, resources.terrainMask, resources.terrainSampler);
}

} // namespace yqlora
