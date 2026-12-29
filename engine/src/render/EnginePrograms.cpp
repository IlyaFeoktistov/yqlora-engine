#include "yqlora/render/EnginePrograms.hpp"

#include "yqlora/render/AtmospherePass.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

namespace yqlora {

namespace {

constexpr std::string_view kFullscreen = "fullscreen.vert";
// Определение, по которому output.glsl выбирает компрессию.
constexpr std::string_view kToneMappingDefinePrefix = "YQLORA_TONE_MAPPING_";
constexpr std::string_view kAerialSlicesDefine = "YQLORA_AERIAL_SLICES";
constexpr std::string_view kBloomThresholdDefine = "YQLORA_BLOOM_THRESHOLD";

// Проход по всему экрану: общая вершинная стадия и своя фрагментная.
EngineProgram fullscreen(std::string_view fragment, std::vector<ShaderDefine> defines = {})
{
    return {std::string(fragment), std::string(kFullscreen), std::string(fragment), std::move(defines)};
}

std::vector<EngineProgram> makePrograms()
{
    std::vector<EngineProgram> list{
        {std::string(programs::kShadowDepth), "shadow/depth.vert", "shadow/depth.frag", {}},
        {std::string(programs::kShadowDepthSkinned),
         "shadow/depth.vert",
         "shadow/depth.frag",
         {{.name = std::string(kSkinnedDefine)}}},
        {std::string(programs::kShadowDepthInstanced),
         "shadow/depth.vert",
         "shadow/depth.frag",
         {{.name = std::string(kInstancedDefine)}}},
        {std::string(programs::kDebugLines), "debug/line.vert", "debug/line.frag", {}},
        {std::string(programs::kUi), "ui/ui.vert", "ui/ui.frag", {}},
        fullscreen(programs::kTransmittance),
        fullscreen(programs::kMultipleScattering),
        fullscreen(programs::kSkyView),
        fullscreen(
            programs::kAerialPerspective,
            {{.name = std::string(kAerialSlicesDefine), .value = std::to_string(AtmospherePass::kAerialSlices)}}
        ),
        fullscreen(programs::kHarmonics),
        fullscreen(programs::kPrefilter),
        fullscreen(programs::kBrdf),
        fullscreen(programs::kEasu),
        fullscreen(programs::kRcas),
        fullscreen(programs::kDownsample),
        {std::string(programs::kBloomPrefilter),
         std::string(kFullscreen),
         std::string(programs::kDownsample),
         {{.name = std::string(kBloomThresholdDefine)}}},
        fullscreen(programs::kUpsample),
        fullscreen(programs::kLuminance),
        fullscreen(programs::kAdapt),
        fullscreen(programs::kTaa),
        fullscreen(programs::kFxaa),
        fullscreen(programs::kDofCoc),
        fullscreen(programs::kDofBlur),
        fullscreen(programs::kDofComposite),
        fullscreen(programs::kMotionTile),
        fullscreen(programs::kMotionNeighbors),
        fullscreen(programs::kMotionBlur),
        fullscreen(programs::kLook),
        fullscreen(programs::kOutline),
        fullscreen(programs::kFlare),
        fullscreen(programs::kShafts),
        fullscreen(programs::kGtao),
        fullscreen(programs::kGtaoDenoise),
        fullscreen(programs::kFogInject),
        fullscreen(programs::kFogIntegrate),
        fullscreen(programs::kCloudNoise),
        fullscreen(programs::kCloudsResolve),
        fullscreen(programs::kGiIntegrate),
        fullscreen(programs::kSsgiTrace),
        fullscreen(programs::kSsgiDenoise),
        fullscreen(programs::kSurfaceDistance),
        fullscreen(programs::kCopy),
        fullscreen(programs::kTerrainLayer),
    };
    for (std::size_t i = 0; i < std::size(EnumNames<ToneMapping>::names); ++i) {
        const auto toneMapping = static_cast<ToneMapping>(i);
        EngineProgram program = fullscreen(
            "output.frag",
            {{.name = std::string(kToneMappingDefinePrefix) + std::string(enumName(toneMapping))}}
        );
        program.name = programs::output(toneMapping);
        list.push_back(std::move(program));
    }

    return list;
}

} // namespace

std::span<const EngineProgram> enginePrograms()
{
    static const std::vector<EngineProgram> list = makePrograms();

    return list;
}

std::string programs::output(ToneMapping toneMapping)
{
    return "output " + std::string(enumName(toneMapping));
}

} // namespace yqlora
