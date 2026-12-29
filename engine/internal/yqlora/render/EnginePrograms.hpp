#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/ToneMapping.hpp"
#include "yqlora/shader/ShaderDefine.hpp"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Программа шейдера прохода движка (тени, вывод, атмосфера, интерфейс):
// что готовит yqlora-shader-cook при сборке движка и что проход берёт по
// имени (engineProgram). Пути - внутри engine/shaders.
struct EngineProgram {
    std::string name;
    std::string vertex;
    std::string fragment;
    std::vector<ShaderDefine> defines;
};

// Все программы проходов движка; список один на сборку и на чтение.
YQLORA_API std::span<const EngineProgram> enginePrograms();

namespace programs {

inline constexpr std::string_view kShadowDepth = "shadow depth";
// Та же глубина для меша со скином (YQLORA_SKINNED).
inline constexpr std::string_view kShadowDepthSkinned = "shadow depth skinned";
// Та же глубина для меша экземплярами (YQLORA_INSTANCED).
inline constexpr std::string_view kShadowDepthInstanced = "shadow depth instanced";
inline constexpr std::string_view kDebugLines = "debug lines";
inline constexpr std::string_view kUi = "ui";
inline constexpr std::string_view kTransmittance = "atmosphere/transmittance.frag";
inline constexpr std::string_view kMultipleScattering = "atmosphere/multiple_scattering.frag";
inline constexpr std::string_view kSkyView = "atmosphere/sky_view.frag";
inline constexpr std::string_view kAerialPerspective = "atmosphere/aerial_perspective.frag";
inline constexpr std::string_view kHarmonics = "environment/harmonics.frag";
inline constexpr std::string_view kPrefilter = "environment/prefilter.frag";
inline constexpr std::string_view kBrdf = "environment/brdf.frag";
inline constexpr std::string_view kEasu = "upscale/easu.frag";
inline constexpr std::string_view kRcas = "upscale/rcas.frag";
inline constexpr std::string_view kDownsample = "post/downsample.frag";
// Тот же фильтр с порогом свечения (YQLORA_BLOOM_THRESHOLD).
inline constexpr std::string_view kBloomPrefilter = "bloom prefilter";
inline constexpr std::string_view kUpsample = "post/upsample.frag";
inline constexpr std::string_view kLuminance = "post/luminance.frag";
inline constexpr std::string_view kAdapt = "post/adapt.frag";
inline constexpr std::string_view kTaa = "post/taa.frag";
inline constexpr std::string_view kFxaa = "post/fxaa.frag";
inline constexpr std::string_view kDofCoc = "post/dof_coc.frag";
inline constexpr std::string_view kDofBlur = "post/dof_blur.frag";
inline constexpr std::string_view kDofComposite = "post/dof_composite.frag";
inline constexpr std::string_view kMotionTile = "post/motion_tile.frag";
inline constexpr std::string_view kMotionNeighbors = "post/motion_neighbors.frag";
inline constexpr std::string_view kMotionBlur = "post/motion_blur.frag";
inline constexpr std::string_view kLook = "post/look.frag";
inline constexpr std::string_view kOutline = "post/outline.frag";
inline constexpr std::string_view kFlare = "post/flare.frag";
inline constexpr std::string_view kShafts = "post/shafts.frag";
inline constexpr std::string_view kGtao = "post/gtao.frag";
inline constexpr std::string_view kGtaoDenoise = "post/gtao_denoise.frag";
inline constexpr std::string_view kFogInject = "post/fog_inject.frag";
inline constexpr std::string_view kFogIntegrate = "post/fog_integrate.frag";
inline constexpr std::string_view kCloudNoise = "post/cloud_noise.frag";
inline constexpr std::string_view kCloudsResolve = "post/clouds_resolve.frag";
inline constexpr std::string_view kGiIntegrate = "post/gi_integrate.frag";
inline constexpr std::string_view kSsgiTrace = "post/ssgi_trace.frag";
inline constexpr std::string_view kSsgiDenoise = "post/ssgi_denoise.frag";
inline constexpr std::string_view kSurfaceDistance = "post/surface_distance.frag";
inline constexpr std::string_view kCopy = "post/copy.frag";
inline constexpr std::string_view kTerrainLayer = "terrain/layer.frag";

// Вывод кадра с компрессией toneMapping: своя программа на каждую.
YQLORA_API std::string output(ToneMapping toneMapping);

} // namespace programs

} // namespace yqlora
