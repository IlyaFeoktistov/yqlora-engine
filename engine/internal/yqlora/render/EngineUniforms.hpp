#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/ShadowCascades.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/rhi/RhiTypes.hpp"
#include "yqlora/shader/ShaderProfile.hpp"
#include "yqlora/shader/UniformLayout.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainLod.hpp"

#include <cstddef>
#include <span>

namespace yqlora {

// Uniform-блоки движка (engine/shaders/include/yqlora/uniforms.glsl) в
// раскладке std140: vec3 занимает 16 байт, матрицы - по столбцам vec4.
// Структуры повторяют её явно; блок каждого шейдера сверяется с раскладками
// ниже при загрузке.
// vec3 и float рядом занимают один vec4: так структуры света без пустот.
struct alignas(16) DirectionalLightUniforms {
    // Куда свет идёт.
    Vec3 direction{0.0f, -1.0f, 0.0f};
    // Множитель света в объёмном тумане.
    float volumetric = 1.0f;
    Vec3 color{0.0f};
    float padding = 0.0f;
};

// Точечный и прожектор. Конус - множитель saturate(cos * angleScale +
// angleOffset), как в glTF KHR_lights_punctual: у точечного scale 0 и
// offset 1, то есть без конуса.
struct alignas(16) PunctualLightUniforms {
    Vec3 position{0.0f};
    float range = 0.0f;
    Vec3 color{0.0f};
    float angleScale = 0.0f;
    Vec3 direction{0.0f, 0.0f, -1.0f};
    float angleOffset = 1.0f;
    // Множитель света в объёмном тумане.
    float volumetric = 1.0f;
};

// Зона ветра (wind.glsl): то же, что WindZoneData, плоско.
struct alignas(16) WindZoneUniforms {
    Mat4 localToWorld{1.0f};
    Mat4 worldToLocal{1.0f};
    // Box: половина размера; Sphere: радиус.
    Vec3 halfSize{0.0f};
    float radius = 0.0f;
    // ZoneShapeType.
    int type = 0;
    float blendDistance = 0.0f;
    float speed = 0.0f;
    // 1 - дует от центра.
    int radial = 0;
    float turbulence = 0.0f;
    float turbulenceScale = 1.0f;
    float gustStrength = 0.0f;
    float gustFrequency = 0.0f;
    float gustScale = 1.0f;
    int seed = 0;
};

struct alignas(16) FrameUniforms {
    // Куда идёт свет солнца; без солнца hasSun = 0. Солнце - directionalLights[0].
    Vec3 sunDirection{0.0f, -1.0f, 0.0f};
    int hasSun = 0;
    // Освещённость от солнца в люксах по каналам, до атмосферы.
    Vec3 sunColor{0.0f};
    int directionalCount = 0;
    int punctualCount = 0;
    // Множитель света и отражений неба (Environment::ambientIntensity).
    float ambientIntensity = 0.0f;
    // Последний мип куба отражений, по которому идёт шероховатость.
    float environmentMaxMip = 0.0f;
    // Угловой радиус солнца в радианах (DirectionalLight3D::angularDiameter):
    // диск на небе.
    float sunAngularRadius = 0.0f;
    // Время игры, секунды (FrameData::time), и оно же без шкалы.
    float time = 0.0f;
    float unscaledTime = 0.0f;
    // FrameData::previousTime.
    float previousTime = 0.0f;
    int windZoneCount = 0;
    DirectionalLightUniforms directionalLights[kMaxDirectionalLights]{};
    PunctualLightUniforms punctualLights[kMaxPunctualLights]{};
    // Карта тени облаков: xy - середина квадрата земли (x, z), z - сторона,
    // w - 1, если карта есть.
    Vec4 cloudShadow{0.0f};
    // Сетка GI: xyz - проба (0, 0, 0), w - множитель света; шаг по осям;
    // проб по осям (x = 0 - GI нет).
    Vec4 giOrigin{0.0f};
    Vec4 giSpacing{1.0f};
    alignas(16) IVec4 giCounts{0};
    WindZoneUniforms windZones[kMaxWindZones]{};
};

struct alignas(16) ViewUniforms {
    Mat4 viewProjection{1.0f};
    // Из точки экрана в мир: по ней небо находит направление пикселя.
    Mat4 inverseViewProjection{1.0f};
    // Без дрожания проекции сглаживания и её же прошлый кадр (векторы движения).
    Mat4 unjitteredViewProjection{1.0f};
    Mat4 previousViewProjection{1.0f};
    Vec3 cameraPosition{0.0f};
    // Сетка объёмного тумана вида (VolumetricFogPass): метры, которые она
    // покрывает, и срезы; 0 срезов - тумана нет.
    float fogDistance = 0.0f;
    int fogSlices = 0;
    // Кадров вида подряд (ViewMotion::frame): шум, который усредняют прошлые
    // кадры.
    int frame = 0;
    // Номер точки дрожания TAA (ViewMotion::phase), без TAA - 0: шум,
    // который меняется с ним, TAA усредняет, а без TAA он стоит на месте.
    int noisePhase = 0;
};

// Атмосфера в единицах шейдера (atmosphere.glsl): км и коэффициенты на км.
// Плотность слоя Рэлея и Ми - exp(высота * densityScale).
struct alignas(16) AtmosphereUniforms {
    Vec3 rayleighScattering{0.0f};
    float bottomRadius = 0.0f;
    Vec3 mieScattering{0.0f};
    float topRadius = 0.0f;
    Vec3 mieExtinction{0.0f};
    float mieAnisotropy = 0.0f;
    Vec3 ozoneAbsorption{0.0f};
    float rayleighDensityScale = 0.0f;
    // Линейный.
    Vec3 groundAlbedo{0.0f};
    float mieDensityScale = 0.0f;
    // 0 - атмосферы нет: небо чёрное, свет солнца не ослабляется, дымки нет.
    int enabled = 0;
    // Сила воздушной перспективы: 0 - без дымки, 1 - физически.
    float aerialPerspective = 0.0f;

    // По полям: байты выравнивания в конце структуры не определены.
    bool operator==(const AtmosphereUniforms&) const = default;
};

// Грань куба, в которую рисуется небо (вариант захвата, sky.glsl).
struct alignas(16) CaptureUniforms {
    int face = 0;
    float size = 0.0f;
};

struct alignas(16) ObjectUniforms {
    Mat4 model{1.0f};
    // mat3 в std140 - три vec4, проще хранить mat4.
    Mat4 normalMatrix{1.0f};
    // Мировая матрица прошлого кадра (векторы движения).
    Mat4 previousModel{1.0f};
    // Меш экземплярами (YQLORA_INSTANCED): от этой точки (камера главного
    // вида, у теней тоже) экземпляры сжимаются в ничто между fadeRange.x и
    // fadeRange.y метров; fadeRange.y <= 0 - не сжимаются.
    Vec4 fadeCamera{0.0f};
    Vec2 fadeRange{0.0f};
    // MeshRenderer::receiveShadows: 0 - тени на объект не падают.
    int receiveShadows = 1;
    // Слой объекта битом (как в LayerMask): декали, в чьих слоях этот бит,
    // ложатся на него; 0 - никакие.
    int layers = 0;
    // DrawItem::lodFade.
    float lodFade = 0.0f;
};

// Блок Object элемента кадра: матрицы, исчезание экземпляров, тени, слой и
// растворение уровня детализации.
// previousWorld - мировая матрица прошлого кадра (векторы движения).
inline ObjectUniforms objectUniforms(const FrameData& frame, const DrawItem& item, const Mat4& previousWorld)
{
    // Нормали поворачиваются вместе с объектом, но неравномерный масштаб
    // их бы исказил: для этого и нужна обратная транспонированная матрица.
    return {
        .model = item.world,
        .normalMatrix = Mat4(glm::transpose(glm::inverse(Mat3(item.world)))),
        .previousModel = previousWorld,
        .fadeCamera = Vec4(fadeCameraOf(frame), 0.0f),
        .fadeRange = item.fade,
        .receiveShadows = item.receiveShadows ? 1 : 0,
        .layers = static_cast<int>(maskOf(item.layer)),
        .lodFade = item.lodFade,
    };
}

// Блок Object группы подмешей (DrawBatch): матрицы - у экземпляров, здесь
// единичные; исчезания экземпляров и растворения уровня нет. Группа
// неподвижна: прошлая матрица - та же.
inline ObjectUniforms batchObjectUniforms(const DrawItem& item)
{
    return {
        .receiveShadows = item.receiveShadows ? 1 : 0,
        .layers = static_cast<int>(maskOf(item.layer)),
    };
}

// Матрицы костей меша со скином (блок Skin в uniforms.glsl): из пространства
// меша в пространство меша по позе костей. Блок занят целиком; кости за
// числом костей скина не читаются.
struct alignas(16) SkinUniforms {
    Mat4 bones[kMaxSkinBones]{};
};

// Эмиттер частиц (particles.glsl): из пространства частиц в мир, сетка
// кадров текстуры, вытягивание и режим отрисовки (ParticleRender).
struct alignas(16) ParticleUniforms {
    Mat4 model{1.0f};
    Vec2 sheetGrid{1.0f};
    float stretch = 0.0f;
    int mode = 0;
};

// Тени вида (shadows.glsl): каскады солнца для его камеры и плитки атласа
// точечных и прожекторов. Смещения - в текселях карты, переводятся в метры
// по размеру текселя в точке.
struct alignas(16) ShadowUniforms {
    Mat4 cascadeMatrices[kMaxShadowCascades]{};
    Mat4 tileMatrices[kMaxShadowTiles]{};
    // Дальние границы каскадов - глубина вида в метрах.
    Vec4 cascadeSplits{0.0f};
    // Ширина квадрата и глубина коробки каскада в метрах.
    Vec4 cascadeWidths{0.0f};
    Vec4 cascadeDepthRanges{0.0f};
    // Взгляд камеры вида: по глубине вдоль него выбирается каскад.
    Vec3 cameraForward{0.0f, 0.0f, -1.0f};
    int cascadeCount = 0;
    // Тени солнца: ShadowMode (0 - нет) и параметры источника.
    int sunShadows = 0;
    float sunShadowStrength = 0.0f;
    float sunShadowSoftness = 0.0f;
    float sunShadowBias = 0.0f;
    float sunShadowNormalBias = 0.0f;
    // Тангенс углового радиуса солнца: ширина полутени на метр от заслоняющего.
    float sunSourceTangent = 0.0f;
    int blockerSamples = 1;
    int filterSamples = 1;
    // Предел ширины полутени в метрах.
    float maxPenumbra = 1.0f;
    // Сторона одного каскада и одной плитки атласа в текселях.
    float cascadeSize = 1.0f;
    float tileSize = 1.0f;
    // ViewData::showShadowCascades.
    int showCascades = 0;
    // По номеру в punctualLights блока Frame: x - первая плитка (-1 - теней
    // нет), y - ShadowMode.
    // ivec4 в std140 выровнен по 16, glm::ivec4 - по 4.
    alignas(16) IVec4 punctualShadows[kMaxPunctualLights]{};
    // strength, softness, bias, normalBias.
    Vec4 punctualShadowParams[kMaxPunctualLights]{};
    // x - радиус источника в метрах, y - масштаб проекции плитки (1 /
    // тангенс половины угла), z - её дальняя плоскость.
    Vec4 punctualShadowSizes[kMaxPunctualLights]{};
    // Камера, для которой построены каскады: по глубине от неё выбирается
    // каскад, кто бы ни рисовал (захват проб GI смотрит из других точек).
    Vec3 cameraPosition{0.0f};
};

// Отступы (padding) в раскладках не перечислены: шейдер их не объявляет.
inline const std::vector<UniformMember> kDirectionalLightMembers{
    YQLORA_UNIFORM_MEMBER(DirectionalLightUniforms, direction),
    YQLORA_UNIFORM_MEMBER(DirectionalLightUniforms, volumetric),
    YQLORA_UNIFORM_MEMBER(DirectionalLightUniforms, color),
};

inline const std::vector<UniformMember> kPunctualLightMembers{
    YQLORA_UNIFORM_MEMBER(PunctualLightUniforms, position),
    YQLORA_UNIFORM_MEMBER(PunctualLightUniforms, range),
    YQLORA_UNIFORM_MEMBER(PunctualLightUniforms, color),
    YQLORA_UNIFORM_MEMBER(PunctualLightUniforms, angleScale),
    YQLORA_UNIFORM_MEMBER(PunctualLightUniforms, direction),
    YQLORA_UNIFORM_MEMBER(PunctualLightUniforms, angleOffset),
    YQLORA_UNIFORM_MEMBER(PunctualLightUniforms, volumetric),
};

inline const std::vector<UniformMember> kWindZoneMembers{
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, localToWorld),
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, worldToLocal),
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, halfSize),
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, radius),
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, type),
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, blendDistance),
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, speed),
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, radial),
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, turbulence),
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, turbulenceScale),
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, gustStrength),
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, gustFrequency),
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, gustScale),
    YQLORA_UNIFORM_MEMBER(WindZoneUniforms, seed),
};

inline const UniformLayout kFrameBlock{
    "Frame",
    {kFrameSet, 0},
    sizeof(FrameUniforms),
    {
        YQLORA_UNIFORM_MEMBER(FrameUniforms, sunDirection),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, hasSun),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, sunColor),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, directionalCount),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, punctualCount),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, ambientIntensity),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, environmentMaxMip),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, sunAngularRadius),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, time),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, unscaledTime),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, previousTime),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, windZoneCount),
        YQLORA_UNIFORM_STRUCT_MEMBER(FrameUniforms, directionalLights, kDirectionalLightMembers),
        YQLORA_UNIFORM_STRUCT_MEMBER(FrameUniforms, punctualLights, kPunctualLightMembers),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, cloudShadow),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, giOrigin),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, giSpacing),
        YQLORA_UNIFORM_MEMBER(FrameUniforms, giCounts),
        YQLORA_UNIFORM_STRUCT_MEMBER(FrameUniforms, windZones, kWindZoneMembers),
    },
};

inline const UniformLayout kViewBlock{
    "View",
    {kViewSet, 0},
    sizeof(ViewUniforms),
    {
        YQLORA_UNIFORM_MEMBER(ViewUniforms, viewProjection),
        YQLORA_UNIFORM_MEMBER(ViewUniforms, inverseViewProjection),
        YQLORA_UNIFORM_MEMBER(ViewUniforms, unjitteredViewProjection),
        YQLORA_UNIFORM_MEMBER(ViewUniforms, previousViewProjection),
        YQLORA_UNIFORM_MEMBER(ViewUniforms, cameraPosition),
        YQLORA_UNIFORM_MEMBER(ViewUniforms, fogDistance),
        YQLORA_UNIFORM_MEMBER(ViewUniforms, fogSlices),
        YQLORA_UNIFORM_MEMBER(ViewUniforms, frame),
        YQLORA_UNIFORM_MEMBER(ViewUniforms, noisePhase),
    },
};

inline const UniformLayout kAtmosphereBlock{
    "Atmosphere",
    {kFrameSet, 1},
    sizeof(AtmosphereUniforms),
    {
        YQLORA_UNIFORM_MEMBER(AtmosphereUniforms, rayleighScattering),
        YQLORA_UNIFORM_MEMBER(AtmosphereUniforms, bottomRadius),
        YQLORA_UNIFORM_MEMBER(AtmosphereUniforms, mieScattering),
        YQLORA_UNIFORM_MEMBER(AtmosphereUniforms, topRadius),
        YQLORA_UNIFORM_MEMBER(AtmosphereUniforms, mieExtinction),
        YQLORA_UNIFORM_MEMBER(AtmosphereUniforms, mieAnisotropy),
        YQLORA_UNIFORM_MEMBER(AtmosphereUniforms, ozoneAbsorption),
        YQLORA_UNIFORM_MEMBER(AtmosphereUniforms, rayleighDensityScale),
        YQLORA_UNIFORM_MEMBER(AtmosphereUniforms, groundAlbedo),
        YQLORA_UNIFORM_MEMBER(AtmosphereUniforms, mieDensityScale),
        YQLORA_UNIFORM_MEMBER(AtmosphereUniforms, enabled),
        YQLORA_UNIFORM_MEMBER(AtmosphereUniforms, aerialPerspective),
    },
};

// Таблицы атмосферы (AtmospherePass), которые читают шейдеры: пропускание
// на кадр, вид неба и воздушная перспектива на вид.
inline constexpr rhi::BindingSlot kTransmittanceLutSlot{kFrameSet, 2};
inline constexpr rhi::BindingSlot kSkyViewLutSlot{kViewSet, 1};
inline constexpr rhi::BindingSlot kAerialPerspectiveLutSlot{kViewSet, 2};

inline const UniformLayout kCaptureBlock{
    "Capture",
    {kObjectSet, 1},
    sizeof(CaptureUniforms),
    {
        YQLORA_UNIFORM_MEMBER(CaptureUniforms, face),
        YQLORA_UNIFORM_MEMBER(CaptureUniforms, size),
    },
};

// Свет неба (EnvironmentLighting), который читают шейдеры освещения.
inline constexpr rhi::BindingSlot kAmbientHarmonicsSlot{kFrameSet, 3};
inline constexpr rhi::BindingSlot kEnvironmentSpecularSlot{kFrameSet, 4};
inline constexpr rhi::BindingSlot kEnvironmentBrdfSlot{kFrameSet, 5};
// Коэффициентов гармоник в текстуре kAmbientHarmonicsSlot (harmonics.glsl).
inline constexpr int kAmbientHarmonicsCount = 9;

inline const UniformLayout kObjectBlock{
    "Object",
    {kObjectSet, 0},
    sizeof(ObjectUniforms),
    {
        YQLORA_UNIFORM_MEMBER(ObjectUniforms, model),
        YQLORA_UNIFORM_MEMBER(ObjectUniforms, normalMatrix),
        YQLORA_UNIFORM_MEMBER(ObjectUniforms, previousModel),
        YQLORA_UNIFORM_MEMBER(ObjectUniforms, fadeCamera),
        YQLORA_UNIFORM_MEMBER(ObjectUniforms, fadeRange),
        YQLORA_UNIFORM_MEMBER(ObjectUniforms, receiveShadows),
        YQLORA_UNIFORM_MEMBER(ObjectUniforms, layers),
        YQLORA_UNIFORM_MEMBER(ObjectUniforms, lodFade),
    },
};

inline const UniformLayout kSkinBlock{
    "Skin",
    {kObjectSet, 3},
    sizeof(SkinUniforms),
    {
        YQLORA_UNIFORM_MEMBER(SkinUniforms, bones),
    },
};

// Те же матрицы костей в прошлом кадре: блок PreviousSkin варианта векторов
// движения (velocity.glsl), раскладка как у Skin.
inline const UniformLayout kPreviousSkinBlock{
    "PreviousSkin",
    {kObjectSet, 4},
    sizeof(SkinUniforms),
    {
        YQLORA_UNIFORM_MEMBER(SkinUniforms, bones),
    },
};

inline const UniformLayout kParticlesBlock{
    "Particles",
    {kObjectSet, 2},
    sizeof(ParticleUniforms),
    {
        YQLORA_UNIFORM_MEMBER(ParticleUniforms, model),
        YQLORA_UNIFORM_MEMBER(ParticleUniforms, sheetGrid),
        YQLORA_UNIFORM_MEMBER(ParticleUniforms, stretch),
        YQLORA_UNIFORM_MEMBER(ParticleUniforms, mode),
    },
};

inline const UniformLayout kShadowBlock{
    "Shadows",
    {kViewSet, 3},
    sizeof(ShadowUniforms),
    {
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, cascadeMatrices),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, tileMatrices),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, cascadeSplits),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, cascadeWidths),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, cascadeDepthRanges),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, cameraForward),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, cascadeCount),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, sunShadows),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, sunShadowStrength),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, sunShadowSoftness),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, sunShadowBias),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, sunShadowNormalBias),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, sunSourceTangent),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, blockerSamples),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, filterSamples),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, maxPenumbra),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, cascadeSize),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, tileSize),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, showCascades),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, punctualShadows),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, punctualShadowParams),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, punctualShadowSizes),
        YQLORA_UNIFORM_MEMBER(ShadowUniforms, cameraPosition),
    },
};

// Карты теней вида: каскады солнца и атлас, каждая и со сравнением
// (фильтр), и как есть (поиск заслоняющих).
inline constexpr rhi::BindingSlot kShadowCascadesSlot{kViewSet, 4};
inline constexpr rhi::BindingSlot kShadowCascadesDepthSlot{kViewSet, 5};
inline constexpr rhi::BindingSlot kShadowAtlasSlot{kViewSet, 6};
inline constexpr rhi::BindingSlot kShadowAtlasDepthSlot{kViewSet, 7};

// Экспозиция вида (ExposurePass): текстура 1 x 1, в которой множитель
// яркости; всё, что пишется в HDR-цель, умножается на него (exposure() в
// uniforms.glsl). Текстура, а не число в блоке View: автоэкспозицию
// считает видеокарта, и её результат не возвращается на процессор.
inline constexpr rhi::BindingSlot kExposureSlot{kViewSet, 8};

// Затенение окружением вида (AmbientOcclusionPass, occlusion.glsl): тексель
// на пиксель кадра, его берёт свет неба в shade().
inline constexpr rhi::BindingSlot kAmbientOcclusionSlot{kViewSet, 13};

// Объёмный туман вида (VolumetricFogPass, fog.glsl): рассеянный по пути свет
// и пропускание до каждого среза сетки, их берут shade() и небо.
inline constexpr rhi::BindingSlot kVolumetricFogSlot{kViewSet, 14};

// Облака (CloudsPass, clouds.glsl): шум формы и деталей на кадр и облака
// вида, которые небо кладёт поверх себя.
inline constexpr rhi::BindingSlot kCloudShapeSlot{kFrameSet, 6};
inline constexpr rhi::BindingSlot kCloudDetailSlot{kFrameSet, 7};
inline constexpr rhi::BindingSlot kCloudsSlot{kViewSet, 15};
// Карта тени облаков на земле (cloud_shadow.glsl): доля света солнца.
inline constexpr rhi::BindingSlot kCloudShadowSlot{kFrameSet, 8};
// Атласы проб GI (GiPass, gi.glsl): освещённость и расстояния до стен.
inline constexpr rhi::BindingSlot kGiIrradianceSlot{kFrameSet, 9};
inline constexpr rhi::BindingSlot kGiDistanceSlot{kFrameSet, 10};
// Экранное GI вида (ScreenGiPass, screen_gi.glsl) и расстояние до
// поверхности в каждом пикселе.
inline constexpr rhi::BindingSlot kScreenGiSlot{kViewSet, 16};
inline constexpr rhi::BindingSlot kSurfaceDistanceSlot{kViewSet, 17};

// Входы своего эффекта постобработки (post.glsl): кадр до эффекта, глубина,
// векторы движения и блок Post.
inline constexpr rhi::BindingSlot kPostColorSlot{kViewSet, 9};
inline constexpr rhi::BindingSlot kPostDepthSlot{kViewSet, 10};
inline constexpr rhi::BindingSlot kPostVelocitySlot{kViewSet, 11};

struct alignas(16) PostUniforms {
    Vec2 screenSize{0.0f};
    float intensity = 1.0f;
};

inline const UniformLayout kPostBlock{
    "Post",
    {kViewSet, 12},
    sizeof(PostUniforms),
    {
        YQLORA_UNIFORM_MEMBER(PostUniforms, screenSize),
        YQLORA_UNIFORM_MEMBER(PostUniforms, intensity),
    },
};

// Декали кадра (DecalTable) и сетка, по которой пиксель их находит
// (DecalGrid), затем слои декалей (DecalAtlas): цвет с покрытием,
// поверхность (нормаль, шероховатость, металличность), свечение.
inline constexpr rhi::BindingSlot kDecalTableSlot{kFrameSet, 11};
inline constexpr rhi::BindingSlot kDecalGridSlot{kFrameSet, 18};
inline constexpr rhi::BindingSlot kDecalColorSlot{kFrameSet, 12};
inline constexpr rhi::BindingSlot kDecalSurfaceSlot{kFrameSet, 13};
inline constexpr rhi::BindingSlot kDecalEmissionSlot{kFrameSet, 14};

// Какой слой запекает шейдер декали (decal.glsl).
struct alignas(16) DecalBakeUniforms {
    int layer = 0;
};

inline const UniformLayout kDecalBakeBlock{
    "DecalBake",
    {kViewSet, 18},
    sizeof(DecalBakeUniforms),
    {
        YQLORA_UNIFORM_MEMBER(DecalBakeUniforms, layer),
    },
};

// Кадр запекания импостера (lighting.glsl, ImpostorBaker): сфера, направление
// кадра и канал.
struct alignas(16) ImpostorBakeUniforms {
    Vec4 centerRadius{0.0f};
    Vec4 direction{0.0f};
    int channel = 0;
};

inline const UniformLayout kImpostorBakeBlock{
    "ImpostorBake",
    {kViewSet, 19},
    sizeof(ImpostorBakeUniforms),
    {
        YQLORA_UNIFORM_MEMBER(ImpostorBakeUniforms, centerRadius),
        YQLORA_UNIFORM_MEMBER(ImpostorBakeUniforms, direction),
        YQLORA_UNIFORM_MEMBER(ImpostorBakeUniforms, channel),
    },
};

// Ландшафт (terrain.glsl): размеры, камера уровней, схождение вершин по
// уровням и слои по каналам весов (вектор на карту весов).

struct alignas(16) TerrainUniforms {
    // x - сторона, y - клеток на сторону, z - нижняя высота, w - диапазон высот.
    Vec4 size{0.0f};
    // xyz - камера уровней в осях ландшафта.
    Vec4 lodCamera{0.0f};
    // По уровням: x - начало схождения, y - конец (terrainMorphRanges).
    Vec4 morph[kMaxTerrainLevels]{};
    // Слой атласа канала весов i: layers[i / 4][i % 4]; -1 - нет.
    IVec4 layers[kTerrainWeightMaps]{};
    Vec4 tiling[kTerrainWeightMaps]{};
    IVec4 triplanar[kTerrainWeightMaps]{};
    int layerCount = 0;
};

inline const UniformLayout kTerrainBlock{
    "Terrain",
    {kObjectSet, 6},
    sizeof(TerrainUniforms),
    {
        YQLORA_UNIFORM_MEMBER(TerrainUniforms, size),
        YQLORA_UNIFORM_MEMBER(TerrainUniforms, lodCamera),
        YQLORA_UNIFORM_MEMBER(TerrainUniforms, morph),
        YQLORA_UNIFORM_MEMBER(TerrainUniforms, layers),
        YQLORA_UNIFORM_MEMBER(TerrainUniforms, tiling),
        YQLORA_UNIFORM_MEMBER(TerrainUniforms, triplanar),
        YQLORA_UNIFORM_MEMBER(TerrainUniforms, layerCount),
    },
};
// Карты ландшафта: высоты, дыры, веса слоёв 0..3 и 4..7.
inline constexpr rhi::BindingSlot kTerrainHeightsSlot{kObjectSet, 7};
inline constexpr rhi::BindingSlot kTerrainHolesSlot{kObjectSet, 8};
inline constexpr rhi::BindingSlot kTerrainWeightsSlots[kTerrainWeightMaps] = {{kObjectSet, 9}, {kObjectSet, 10}};
// Слои ландшафтов кадра (TerrainLayerAtlas): цвет, нормали, маска.
inline constexpr rhi::BindingSlot kTerrainAlbedoSlot{kFrameSet, 15};
inline constexpr rhi::BindingSlot kTerrainNormalSlot{kFrameSet, 16};
inline constexpr rhi::BindingSlot kTerrainMaskSlot{kFrameSet, 17};

// Данные блока Frame из снимка кадра.
YQLORA_API FrameUniforms frameUniforms(const FrameData& frame);

// Данные блока Shadows вида view с каскадами солнца cascades (пусто -
// солнце без теней).
YQLORA_API ShadowUniforms
shadowUniforms(const FrameData& frame, const ViewData& view, std::span<const ShadowCascade> cascades);

// Матрицы костей рисования item со скином в блок Skin (остальные - единичные).
// Блок занят целиком, поэтому он кладётся в кольцо и привязывается
// (setSkinUniforms) один раз на скин, а не на каждый подмеш.
YQLORA_API UniformSlice pushSkinUniforms(UniformRing& uniforms, const FrameData& frame, const DrawItem& item);
// То же из своих матриц по местам FrameData::skinMatrices (прошлый кадр).
YQLORA_API UniformSlice pushSkinUniforms(UniformRing& uniforms, std::span<const Mat4> matrices, const DrawItem& item);

// Данные блока Atmosphere из настроек атмосферы окружения.
YQLORA_API AtmosphereUniforms atmosphereUniforms(const Atmosphere& atmosphere);

// Что рисует вариант облаков шейдера неба (clouds.glsl, CloudPass).
enum class CloudPassMode : int {
    View = 0,
    Shadow = 1,
};

struct alignas(16) CloudPassUniforms {
    int mode = static_cast<int>(CloudPassMode::View);
};

inline const UniformLayout kCloudPassBlock{
    "CloudPass",
    {kObjectSet, 5},
    sizeof(CloudPassUniforms),
    {
        YQLORA_UNIFORM_MEMBER(CloudPassUniforms, mode),
    },
};

// Все блоки движка: их сверяют все шейдеры.
inline const UniformLayout* const kEngineBlocks[] = {
    &kFrameBlock,
    &kAtmosphereBlock,
    &kViewBlock,
    &kObjectBlock,
    &kCaptureBlock,
    &kShadowBlock,
    &kParticlesBlock,
    &kSkinBlock,
    &kPreviousSkinBlock,
    &kPostBlock,
    &kCloudPassBlock,
    &kDecalBakeBlock,
    &kImpostorBakeBlock,
    &kTerrainBlock,
};

} // namespace yqlora
