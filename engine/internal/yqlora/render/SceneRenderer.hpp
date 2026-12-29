#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/rhi/RhiTypes.hpp"

#include <memory>
#include <optional>

namespace yqlora {

class AtmospherePass;
class BloomPass;
class DebugLinePass;
class DofPass;
class MotionBlurPass;
class DownsamplePass;
class EnvironmentLighting;
class LookPass;
class OutlineEffectPass;
class PostEffectPass;
class LensPass;
class GradingLutTexture;
class HistoryTextures;
class MotionHistory;
class FxaaPass;
class DecalAtlas;
class DecalTable;
class GiPass;
class TaaPass;
class AmbientOcclusionPass;
class CloudsPass;
class DepthPrepass;
class ExposurePass;
class MeshPass;
class ParticlePass;
class OutputPass;
class ScreenGiPass;
class ShadowPass;
class TerrainPass;
class UiPass;
class UpscalePass;
class VolumetricFogPass;
class TransientTextures;
struct RenderContext;

namespace rhi {
class Texture;
} // namespace rhi

// Граф кадра сцены: таблицы атмосферы, карты теней, виды по очереди в линейную HDR-цель
// (объёмный туман, предпроход глубины, затенение окружением, непрозрачное,
// небо, прозрачное, отладочные линии), проход вывода в итоговую цель, затем
// проходы владельцев видов и интерфейс игрока. Устройство, показ кадра и
// интерфейс - у Renderer; здесь только то, что и в каком порядке рисуется.
class YQLORA_API SceneRenderer {
public:
    // history - текстуры истории видов (автоэкспозиция), их кадры
    // заканчивает владелец, как и временные.
    // motion - прошлые кадры видов (векторы движения), его кадры тоже
    // заканчивает владелец.
    SceneRenderer(
        const RenderContext& context,
        TransientTextures& transients,
        HistoryTextures& history,
        MotionHistory& motion
    );
    ~SceneRenderer();

    SceneRenderer(const SceneRenderer&) = delete;
    SceneRenderer& operator=(const SceneRenderer&) = delete;

    // Записывает кадр в команды устройства. color и depth - итоговая цель;
    // finalColorState - в каком состоянии оставить цвет (nullopt - как был).
    void draw(
        const FrameData& frame,
        rhi::Texture& color,
        rhi::Texture& depth,
        std::optional<rhi::ResourceState> finalColorState
    );

    // Кадр показан: отпускает копии ресурсов, которых давно нет.
    void endFrame();

private:
    const RenderContext& m_context;
    TransientTextures& m_transients;
    MotionHistory& m_motion;
    // Раньше теней и проб GI: они рисуют ландшафты им.
    std::unique_ptr<TerrainPass> m_terrain;
    std::unique_ptr<AtmospherePass> m_atmosphere;
    std::unique_ptr<DebugLinePass> m_debugLines;
    std::unique_ptr<EnvironmentLighting> m_environment;
    std::unique_ptr<DownsamplePass> m_downsample;
    std::unique_ptr<ExposurePass> m_exposure;
    std::unique_ptr<BloomPass> m_bloom;
    std::unique_ptr<DepthPrepass> m_prepass;
    std::unique_ptr<AmbientOcclusionPass> m_ambientOcclusion;
    std::unique_ptr<VolumetricFogPass> m_fog;
    std::unique_ptr<CloudsPass> m_clouds;
    std::unique_ptr<TaaPass> m_taa;
    std::unique_ptr<FxaaPass> m_fxaa;
    std::unique_ptr<DofPass> m_dof;
    std::unique_ptr<MotionBlurPass> m_motionBlur;
    std::unique_ptr<LookPass> m_look;
    std::unique_ptr<OutlineEffectPass> m_outline;
    std::unique_ptr<LensPass> m_lens;
    std::unique_ptr<GradingLutTexture> m_gradingLut;
    std::unique_ptr<PostEffectPass> m_postEffects;
    std::unique_ptr<MeshPass> m_meshPass;
    std::unique_ptr<ParticlePass> m_particlePass;
    std::unique_ptr<OutputPass> m_outputPass;
    std::unique_ptr<ShadowPass> m_shadowPass;
    std::unique_ptr<UiPass> m_uiPass;
    std::unique_ptr<UpscalePass> m_upscalePass;
    // Пробы GI рисуют сцену предпроходом и основным проходом выше.
    std::unique_ptr<GiPass> m_gi;
    std::unique_ptr<ScreenGiPass> m_screenGi;
    std::unique_ptr<DecalAtlas> m_decals;
    std::unique_ptr<DecalTable> m_decalTable;
};

} // namespace yqlora
