#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Curve.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// По какой части кадра автоэкспозиция меряет яркость.
enum class ExposureMetering : std::uint8_t {
    // Весь кадр поровну.
    Average,
    // Середина кадра весит больше краёв.
    CenterWeighted,
    // Только середина кадра.
    Spot,
};

// Пределы экспозиции в EV100: от ночи под луной до снега под солнцем.
inline constexpr float kMinExposureEv = -10.0f;
inline constexpr float kMaxExposureEv = 24.0f;
// Скорость привыкания глаза, EV в секунду: на свет быстрее, чем в темноту.
inline constexpr float kDefaultExposureSpeedUp = 3.0f;
inline constexpr float kDefaultExposureSpeedDown = 1.0f;
inline constexpr float kMaxExposureSpeed = 100.0f;
inline constexpr float kMaxExposureCompensation = 10.0f;

// Автоэкспозиция: кадр сам подбирает EV100 по яркости того, что видно, и
// плавно привыкает к ней. Включённая заменяет ручную экспозицию камеры.
struct AutoExposure {
    bool enabled = true;
    float minEv = -4.0f;
    float maxEv = 18.0f;
    // Поправка в EV поверх подобранной: +1 - кадр вдвое светлее.
    float compensation = 0.0f;
    float speedUp = kDefaultExposureSpeedUp;
    float speedDown = kDefaultExposureSpeedDown;
    ExposureMetering metering = ExposureMetering::CenterWeighted;

    bool operator==(const AutoExposure&) const = default;
};

// Свечение ярких мест: доля энергии каждого пикселя расходится вокруг него.
// Без порога заметно светится только то, что намного ярче белого.
struct Bloom {
    bool enabled = true;
    // Доля энергии пикселя, которая расходится вокруг.
    float intensity = 0.04f;
    // Ширина свечения: 0 - узкое, 1 - на весь кадр.
    float scatter = 0.85f;
    // Яркость, ниже которой пиксель не светится (после экспозиции); 0 -
    // без порога, светится всё по своей энергии.
    float threshold = 0.0f;
    // Мягкость порога: доля порога, за которую свечение нарастает.
    float knee = 0.5f;
    // Цвет свечения (sRGB).
    Vec3 tint{1.0f};

    bool operator==(const Bloom&) const = default;
};

// Как сглаживаются лесенки краёв.
enum class AntialiasingMode : std::uint8_t {
    None,
    // По одному кадру после тональной компрессии: дёшево, мелкие детали
    // мерцают при движении.
    Fxaa,
    // По кадрам со сдвигом проекции и векторами движения: гладко и без
    // мерцания, ценой лёгкой мягкости.
    Taa,
};

inline constexpr float kDefaultTaaSharpness = 0.25f;

struct Antialiasing {
    AntialiasingMode mode = AntialiasingMode::Taa;
    // Резкость TAA: 0 - мягко, 1 - заметно резче.
    float sharpness = kDefaultTaaSharpness;

    bool operator==(const Antialiasing&) const = default;
};

inline constexpr float kDefaultAmbientOcclusionRadius = 0.75f;
inline constexpr float kMaxAmbientOcclusionRadius = 10.0f;
inline constexpr float kMaxAmbientOcclusionIntensity = 4.0f;
inline constexpr int kDefaultAmbientOcclusionDirections = 3;
inline constexpr int kMaxAmbientOcclusionDirections = 8;
inline constexpr int kDefaultAmbientOcclusionSteps = 4;
inline constexpr int kMaxAmbientOcclusionSteps = 16;

// Затенение окружением: в складках, углах, щелях и там, где предметы
// касаются земли, свет неба и отражения слабее, и предметы стоят на земле,
// а не парят над ней. Прямой свет не гасит.
struct AmbientOcclusion {
    bool enabled = true;
    // Степень видимости неба: 1 - как она есть, больше - темнее, 0 - без
    // затенения.
    float intensity = 1.0f;
    // Метры: дальше этого соседние поверхности не затеняют.
    float radius = kDefaultAmbientOcclusionRadius;
    // Доля радиуса у его края, на которой затенение сходит на нет.
    float falloff = 0.6f;
    // Направлений поиска на пиксель и шагов вдоль каждого: больше -
    // меньше шума, дороже.
    int directions = kDefaultAmbientOcclusionDirections;
    int steps = kDefaultAmbientOcclusionSteps;
    // Считать в половине разрешения: вчетверо дешевле, мельче детали мягче.
    bool halfResolution = false;

    bool operator==(const AmbientOcclusion&) const = default;
};

inline constexpr float kDefaultFocusDistance = 10.0f;
inline constexpr float kDefaultAperture = 2.8f;
// Высота кадра полнокадрового датчика, мм: из неё и угла обзора камеры
// выходит фокусное расстояние объектива.
inline constexpr float kDefaultSensorHeight = 24.0f;
inline constexpr int kDefaultApertureBlades = 6;
inline constexpr int kMaxApertureBlades = 16;
inline constexpr float kMinAperture = 0.7f;
inline constexpr float kMaxAperture = 64.0f;
// Предел кружка нерезкости в пикселях при высоте кадра 1080: дальше размытие
// не растёт (цена прохода растёт с ним).
inline constexpr float kDefaultMaxBlur = 24.0f;
inline constexpr float kMaxBlurLimit = 64.0f;

// Глубина резкости объектива: резко только то, что на расстоянии фокуса,
// ближе и дальше - размыто кружком нерезкости настоящей линзы, по
// диафрагме и фокусному расстоянию (из угла обзора камеры и sensorHeight).
struct DepthOfField {
    bool enabled = false;
    // Метры от камеры.
    float focusDistance = kDefaultFocusDistance;
    // Узел, на который наведён фокус: если задан, расстояние до него
    // заменяет focusDistance.
    NodeRef focusNode{};
    // Диафрагма, f-число: меньше - сильнее размытие.
    float aperture = kDefaultAperture;
    float sensorHeight = kDefaultSensorHeight;
    // Лепестков диафрагмы: форма боке; меньше 3 - круг.
    int blades = kDefaultApertureBlades;
    bool nearBlur = true;
    bool farBlur = true;
    float maxBlur = kDefaultMaxBlur;

    bool operator==(const DepthOfField&) const = default;
};

inline constexpr float kDefaultFogDistance = 96.0f;
inline constexpr float kMinFogDistance = 1.0f;
inline constexpr float kMaxFogDistance = 1000.0f;
// Ближе к 1 функция фазы вырождается в луч.
inline constexpr float kMaxFogAnisotropy = 0.9f;
inline constexpr int kDefaultFogSlices = 64;
inline constexpr int kMinFogSlices = 8;
inline constexpr int kMaxFogSlices = 128;
inline constexpr float kMaxFogDensity = 1.0f;

// Объёмный туман: свет рассеивается самим воздухом, и видны лучи солнца
// сквозь деревья и окна, конус фонаря, ореол вокруг ламп, а тени их режут.
// Ближе distance; дальше остаётся воздушная перспектива атмосферы.
struct VolumetricFog {
    bool enabled = true;
    // Ослабление света на метр у основания: 0.002 - лёгкая дымка, 0.05 -
    // густой туман.
    float density = 0.002f;
    // Доля ослабленного света, которая рассеивается, а не поглощается, по
    // каналам (sRGB): цвет тумана.
    Vec3 albedo{0.9f};
    // Куда рассеивается свет: 0 - во все стороны поровну, ближе к 1 - вперёд,
    // и туман светится в сторону солнца.
    float anisotropy = 0.6f;
    // Высота, метры: ниже - полная плотность, выше - реже.
    float baseHeight = 0.0f;
    // Насколько быстро туман редеет с высотой, на метр: 0 - всюду одинаков.
    float heightFalloff = 0.05f;
    // Метры от камеры, которые покрывает сетка тумана.
    float distance = kDefaultFogDistance;
    // Доля света неба в тумане.
    float skyLight = 1.0f;
    // Срезов сетки по глубине: больше - точнее тени в тумане, дороже.
    int slices = kDefaultFogSlices;

    bool operator==(const VolumetricFog&) const = default;
};

inline constexpr float kDefaultShutterAngle = 180.0f;
inline constexpr float kMaxShutterAngle = 360.0f;
inline constexpr int kDefaultMotionBlurSamples = 12;
inline constexpr int kMaxMotionBlurSamples = 64;
// Длина смаза не больше этой доли высоты кадра.
inline constexpr float kDefaultMaxMotionBlur = 0.05f;

// Размытие в движении, как у камеры с выдержкой: за время открытого
// затвора предметы и вид сдвигаются, и их след смазывается.
struct MotionBlur {
    bool enabled = true;
    // Угол затвора в градусах: доля кадра, пока затвор открыт (180 -
    // половина), 0 - без смаза.
    float shutterAngle = kDefaultShutterAngle;
    int samples = kDefaultMotionBlurSamples;
    // Доля смаза от поворота и движения камеры и от движения предметов.
    float cameraShare = 1.0f;
    float objectShare = 1.0f;
    float maxBlur = kDefaultMaxMotionBlur;

    bool operator==(const MotionBlur&) const = default;
};

// Эффекты вида картинки ниже работают по готовой картинке после тональной
// компрессии, одним проходом; при силе 0 картинка та же, что без них.

// Затемнение к краям кадра, как у объектива.
struct Vignette {
    bool enabled = false;
    float intensity = 0.3f;
    // Насколько плавно затемнение нарастает от середины.
    float smoothness = 0.5f;
    // 1 - круг, 0 - по форме кадра.
    float roundness = 1.0f;
    // Цвет краёв (sRGB).
    Vec3 color{0.0f};

    bool operator==(const Vignette&) const = default;
};

// Зерно плёнки: шум, свой в каждом кадре.
struct FilmGrain {
    bool enabled = false;
    float intensity = 0.2f;
    // Размер зерна в пикселях.
    float size = 1.5f;
    // Насколько зерна меньше в светлом: 0 - везде поровну, 1 - в белом нет.
    float response = 0.8f;

    bool operator==(const FilmGrain&) const = default;
};

// Цветная кайма к краям кадра: объектив по-разному преломляет красный и
// синий.
struct ChromaticAberration {
    bool enabled = false;
    float intensity = 0.5f;

    bool operator==(const ChromaticAberration&) const = default;
};

// Изгиб прямых объективом: больше 0 - бочка, меньше - подушка.
struct LensDistortion {
    bool enabled = false;
    float intensity = 0.0f;
    // Увеличение картинки, чтобы края после изгиба не уходили за кадр.
    float scale = 1.0f;

    bool operator==(const LensDistortion&) const = default;
};

inline constexpr int kDefaultFlareGhosts = 4;
inline constexpr int kMaxFlareGhosts = 8;

// Блики объектива: отражения ярких источников (солнца, ламп) на линии
// через середину кадра и ореол вокруг неё, как их даёт объектив камеры.
struct LensFlare {
    bool enabled = false;
    float intensity = 1.0f;
    // Яркость после экспозиции, выше которой источник даёт блики.
    float threshold = 1.0f;
    int ghosts = kDefaultFlareGhosts;
    // Шаг бликов вдоль линии через середину кадра.
    float spacing = 0.3f;
    // Радиус ореола в долях кадра.
    float haloWidth = 0.45f;
    // Яркость ореола как доля яркости бликов.
    float haloIntensity = 0.3f;
    // Расхождение цветов в бликах.
    float chromaticShift = 0.01f;
    // Лучи поверх бликов (картинка по середине кадра), вертятся с камерой.
    Ref<TextureAsset> starburst{builtin::kLensStarburstTexture};

    bool operator==(const LensFlare&) const = default;
};

// Грязь на объективе: пятна и разводы, которые видно только там, где через
// объектив идёт яркий свет (свечение, блики, шахты).
struct LensDirt {
    bool enabled = false;
    float intensity = 1.0f;
    Ref<TextureAsset> texture{builtin::kLensDirtTexture};

    bool operator==(const LensDirt&) const = default;
};

inline constexpr int kDefaultShaftSamples = 64;
inline constexpr int kMaxShaftSamples = 128;

// Световые шахты: лучи от солнца на экране, которые перекрывают предметы
// по глубине кадра. Солнце позади камеры их не даёт.
struct LightShafts {
    bool enabled = false;
    float intensity = 1.0f;
    // Доля пути до солнца, по которой собирается свет: длина лучей.
    float length = 0.6f;
    // Насколько свет гаснет с каждой выборкой дальше от пикселя.
    float decay = 0.97f;
    // Цвет поверх цвета неба (sRGB).
    Vec3 tint{1.0f};
    int samples = kDefaultShaftSamples;

    bool operator==(const LightShafts&) const = default;
};

// Стилизующие эффекты ниже по умолчанию выключены: мультяшный или
// пиксельный вид, когда он нужен.

inline constexpr int kMaxOutlineWidth = 8;
inline constexpr float kDefaultOutlineFadeStart = 50.0f;
inline constexpr float kDefaultOutlineFadeEnd = 100.0f;

// Контур предметов: линии там, где за краем предмета глубина кадра
// скачет, и там, где поверхность резко изгибается (рёбра), по нормалям из
// глубины. Рисуется по кадру до сглаживания, поэтому линии сглажены вместе
// с ним.
struct Outline {
    bool enabled = false;
    float intensity = 1.0f;
    // Цвет линий (sRGB); он проходит тональную компрессию, как сцена.
    Vec3 color{0.0f};
    // Толщина в пикселях.
    int width = 1;
    // Насколько поверхность за краем отстоит от плоскости ближней, в долях
    // расстояния до камеры, чтобы край стал линией.
    float depthThreshold = 0.05f;
    // Угол между нормалями соседних пикселей, градусы, больше которого
    // изгиб - ребро; 180 - рёбер нет, только края.
    float normalThreshold = 45.0f;
    // С какого расстояния, м, контур бледнеет и где пропадает совсем.
    float fadeStart = kDefaultOutlineFadeStart;
    float fadeEnd = kDefaultOutlineFadeEnd;

    bool operator==(const Outline&) const = default;
};

// В каком виде цвета делятся на полосы.
enum class PosterizeSpace : std::uint8_t {
    // Как их видит экран (sRGB): полосы ровные на глаз.
    Display,
    // В линейном свете: в тенях полос меньше, в светлом больше.
    LinearLight,
};

inline constexpr int kMinPosterizeBands = 2;
inline constexpr int kMaxPosterizeBands = 64;

// Полосы цвета: каждый канал готовой картинки - не больше bands значений.
struct Posterize {
    bool enabled = false;
    float intensity = 1.0f;
    int bands = 6;
    PosterizeSpace colorSpace = PosterizeSpace::Display;

    bool operator==(const Posterize&) const = default;
};

inline constexpr int kMaxPixelSize = 64;

// Крупные пиксели: картинка по сетке из квадратов size x size пикселей
// кадра, каждый одного цвета, без размытия.
struct Pixelate {
    bool enabled = false;
    int size = 4;

    bool operator==(const Pixelate&) const = default;
};

inline constexpr float kMaxColorBalance = 100.0f;
inline constexpr float kMaxHueShift = 180.0f;

// Цветокоррекция картинки после тональной компрессии: всё ниже и файл .cube
// запекаются в одну таблицу цветов, поэтому десять настроек стоят столько
// же, сколько одна. При значениях по умолчанию картинка та же.
struct ColorGrading {
    bool enabled = false;
    // Баланс белого: меньше 0 - холоднее (синее), больше - теплее.
    float temperature = 0.0f;
    // Меньше 0 - зеленее, больше - пурпурнее.
    float tint = 0.0f;
    // Экспозиция поверх кадра, в ступенях.
    float postExposure = 0.0f;
    // 1 - как есть, больше - контрастнее вокруг среднего серого.
    float contrast = 1.0f;
    // 0 - серая картинка, 1 - как есть.
    float saturation = 1.0f;
    // Поворот оттенков, градусы.
    float hueShift = 0.0f;
    // Подъём теней, степень средних тонов и усиление светлых по каналам.
    Vec3 lift{0.0f};
    Vec3 gamma{1.0f};
    Vec3 gain{1.0f};
    // Кривая яркости 0..1 для всех каналов; без ключей - как есть.
    Curve curve{};
    // Таблица .cube поверх всего и её доля.
    Ref<ColorLutAsset> lut{};
    float lutIntensity = 1.0f;

    bool operator==(const ColorGrading&) const = default;
};

// Где в кадре рисуется свой эффект.
enum class PostEffectPoint : std::uint8_t {
    // По линейному HDR-кадру с экспозицией, до свечения и тональной компрессии.
    BeforeToneMap,
    // По картинке после тональной компрессии, в sRGB.
    AfterToneMap,
};

// Свой эффект игры: материал шейдера с post.glsl, где и в каком порядке он
// рисуется и его доля. В стеке своя только доля смешивается по весу слоя:
// эффект объёма на половине веса - половина эффекта; параметры материала
// меняются из кода, как у любого материала.
struct PostProcessEffect {
    Ref<MaterialAsset> material{};
    PostEffectPoint point = PostEffectPoint::AfterToneMap;
    // Меньше - раньше.
    int order = 0;
    float intensity = 1.0f;

    bool operator==(const PostProcessEffect&) const = default;
};

// Все эффекты постобработки, по записи на эффект. Новый эффект - новая
// запись здесь, её строка в описании ниже и свой проход.
struct PostProcessEffects {
    AutoExposure autoExposure;
    Bloom bloom;
    Antialiasing antialiasing;
    AmbientOcclusion ambientOcclusion;
    VolumetricFog volumetricFog;
    DepthOfField depthOfField;
    MotionBlur motionBlur;
    Vignette vignette;
    FilmGrain filmGrain;
    ChromaticAberration chromaticAberration;
    LensDistortion lensDistortion;
    LensFlare lensFlare;
    LensDirt lensDirt;
    LightShafts lightShafts;
    ColorGrading colorGrading;
    Outline outline;
    Posterize posterize;
    Pixelate pixelate;
    // Свои эффекты: из всех слоёв стека, у каждого материала - один, доля
    // по весам слоёв.
    std::vector<PostProcessEffect> custom;

    bool operator==(const PostProcessEffects&) const = default;
};

// Настройки камеры или объёма поверх того, что под ними: значения эффектов
// и пути полей, которые они заменяют ("bloom.intensity"). Поле без пути в
// overrides не трогается, сколько бы оно ни было.
struct YQLORA_API PostProcessSettings {
    PostProcessEffects effects;
    std::vector<std::string> overrides;

    bool overridden(std::string_view path) const;
    void setOverridden(std::string_view path, bool on);
    // Отмечает поле path заменённым со значением из below - того, что под
    // этими настройками сейчас, поэтому картинка не прыгает. Уже заменённое
    // поле и путь, которого нет у эффектов, не трогает.
    void overrideFrom(std::string_view path, const PostProcessEffects& below);

    // Задаёт поле field эффекта effect и отмечает его заменённым:
    // settings.set(&PostProcessEffects::bloom, &Bloom::intensity, 0.1f).
    template <typename Effect, typename Value>
    void set(Effect PostProcessEffects::* effect, Value Effect::* field, const Value& value)
    {
        effects.*effect.*field = value;
        setOverridden(postProcessPath(effect, field), true);
    }

    template <typename Effect, typename Value>
    static std::string postProcessPath(Effect PostProcessEffects::* effect, Value Effect::* field)
    {
        return std::string(recordFieldName(effect)) + kPathSeparator + std::string(recordFieldName(field));
    }

    static constexpr char kPathSeparator = '.';

    bool operator==(const PostProcessSettings&) const = default;
};

// Все эффекты выключены: кадр выходит таким, как нарисован. Так рисуется
// вид не через камеру сцены (тесты, свои кадры).
YQLORA_API PostProcessEffects noPostProcess();

// Слой стека: настройки и доля, с которой они ложатся.
struct PostProcessLayer {
    const PostProcessSettings* settings = nullptr;
    float weight = 1.0f;
};

// Эффекты кадра: поверх defaults слои по порядку, у каждого только
// заменённые поля, каждое смешано со значением под ним по весу слоя
// (blendProperty). Путь, которого нет у эффектов, пропускается.
YQLORA_API PostProcessEffects
blendPostProcess(const PostProcessEffects& defaults, std::span<const PostProcessLayer> layers);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::ExposureMetering, "Average", "CenterWeighted", "Spot")
YQLORA_ENUM_NAMES(yqlora::AntialiasingMode, "None", "Fxaa", "Taa")
YQLORA_ENUM_NAMES(yqlora::PostEffectPoint, "BeforeToneMap", "AfterToneMap")
YQLORA_ENUM_NAMES(yqlora::PosterizeSpace, "Display", "LinearLight")

YQLORA_RECORD(
    yqlora::AutoExposure,
    field("enabled", &yqlora::AutoExposure::enabled),
    field("minEv", &yqlora::AutoExposure::minEv).range(yqlora::kMinExposureEv, yqlora::kMaxExposureEv),
    field("maxEv", &yqlora::AutoExposure::maxEv).range(yqlora::kMinExposureEv, yqlora::kMaxExposureEv),
    field("compensation", &yqlora::AutoExposure::compensation)
        .range(-yqlora::kMaxExposureCompensation, yqlora::kMaxExposureCompensation),
    field("speedUp", &yqlora::AutoExposure::speedUp).range(0.0f, yqlora::kMaxExposureSpeed),
    field("speedDown", &yqlora::AutoExposure::speedDown).range(0.0f, yqlora::kMaxExposureSpeed),
    field("metering", &yqlora::AutoExposure::metering)
)

YQLORA_RECORD(
    yqlora::Bloom,
    field("enabled", &yqlora::Bloom::enabled),
    field("intensity", &yqlora::Bloom::intensity).range(0.0f, 1.0f),
    field("scatter", &yqlora::Bloom::scatter).range(0.0f, 1.0f),
    field("threshold", &yqlora::Bloom::threshold).min(0.0f),
    field("knee", &yqlora::Bloom::knee).range(0.0f, 1.0f),
    field("tint", &yqlora::Bloom::tint, PropertyHint::Color)
)

YQLORA_RECORD(
    yqlora::Antialiasing,
    field("mode", &yqlora::Antialiasing::mode),
    field("sharpness", &yqlora::Antialiasing::sharpness).range(0.0f, 1.0f).shownWhen("mode", {"Taa"})
)

YQLORA_RECORD(
    yqlora::AmbientOcclusion,
    field("enabled", &yqlora::AmbientOcclusion::enabled),
    field("intensity", &yqlora::AmbientOcclusion::intensity).range(0.0f, yqlora::kMaxAmbientOcclusionIntensity),
    field("radius", &yqlora::AmbientOcclusion::radius).range(0.05f, yqlora::kMaxAmbientOcclusionRadius),
    field("falloff", &yqlora::AmbientOcclusion::falloff).range(0.05f, 1.0f),
    field("directions", &yqlora::AmbientOcclusion::directions)
        .range(1.0f, static_cast<float>(yqlora::kMaxAmbientOcclusionDirections)),
    field("steps", &yqlora::AmbientOcclusion::steps).range(1.0f, static_cast<float>(yqlora::kMaxAmbientOcclusionSteps)),
    field("halfResolution", &yqlora::AmbientOcclusion::halfResolution)
)

YQLORA_RECORD(
    yqlora::VolumetricFog,
    field("enabled", &yqlora::VolumetricFog::enabled),
    field("density", &yqlora::VolumetricFog::density).range(0.0f, yqlora::kMaxFogDensity),
    field("albedo", &yqlora::VolumetricFog::albedo, PropertyHint::Color),
    field("anisotropy", &yqlora::VolumetricFog::anisotropy)
        .range(-yqlora::kMaxFogAnisotropy, yqlora::kMaxFogAnisotropy),
    field("baseHeight", &yqlora::VolumetricFog::baseHeight),
    field("heightFalloff", &yqlora::VolumetricFog::heightFalloff).range(0.0f, 1.0f),
    field("distance", &yqlora::VolumetricFog::distance).range(yqlora::kMinFogDistance, yqlora::kMaxFogDistance),
    field("skyLight", &yqlora::VolumetricFog::skyLight).range(0.0f, 1.0f),
    field("slices", &yqlora::VolumetricFog::slices)
        .range(static_cast<float>(yqlora::kMinFogSlices), static_cast<float>(yqlora::kMaxFogSlices))
)

YQLORA_RECORD(
    yqlora::DepthOfField,
    field("enabled", &yqlora::DepthOfField::enabled),
    field("focusDistance", &yqlora::DepthOfField::focusDistance).min(0.01f),
    field("focusNode", &yqlora::DepthOfField::focusNode),
    field("aperture", &yqlora::DepthOfField::aperture).range(yqlora::kMinAperture, yqlora::kMaxAperture),
    field("sensorHeight", &yqlora::DepthOfField::sensorHeight).range(1.0f, 100.0f),
    field("blades", &yqlora::DepthOfField::blades).range(0.0f, static_cast<float>(yqlora::kMaxApertureBlades)),
    field("nearBlur", &yqlora::DepthOfField::nearBlur),
    field("farBlur", &yqlora::DepthOfField::farBlur),
    field("maxBlur", &yqlora::DepthOfField::maxBlur).range(1.0f, yqlora::kMaxBlurLimit)
)

YQLORA_RECORD(
    yqlora::MotionBlur,
    field("enabled", &yqlora::MotionBlur::enabled),
    field("shutterAngle", &yqlora::MotionBlur::shutterAngle, PropertyHint::Angle).range(0.0f, yqlora::kMaxShutterAngle),
    field("samples", &yqlora::MotionBlur::samples).range(2.0f, static_cast<float>(yqlora::kMaxMotionBlurSamples)),
    field("cameraShare", &yqlora::MotionBlur::cameraShare).range(0.0f, 1.0f),
    field("objectShare", &yqlora::MotionBlur::objectShare).range(0.0f, 1.0f),
    field("maxBlur", &yqlora::MotionBlur::maxBlur).range(0.0f, 0.25f)
)

YQLORA_RECORD(
    yqlora::Vignette,
    field("enabled", &yqlora::Vignette::enabled),
    field("intensity", &yqlora::Vignette::intensity).range(0.0f, 1.0f),
    field("smoothness", &yqlora::Vignette::smoothness).range(0.01f, 1.0f),
    field("roundness", &yqlora::Vignette::roundness).range(0.0f, 1.0f),
    field("color", &yqlora::Vignette::color, PropertyHint::Color)
)

YQLORA_RECORD(
    yqlora::FilmGrain,
    field("enabled", &yqlora::FilmGrain::enabled),
    field("intensity", &yqlora::FilmGrain::intensity).range(0.0f, 1.0f),
    field("size", &yqlora::FilmGrain::size).range(0.3f, 3.0f),
    field("response", &yqlora::FilmGrain::response).range(0.0f, 1.0f)
)

YQLORA_RECORD(
    yqlora::ChromaticAberration,
    field("enabled", &yqlora::ChromaticAberration::enabled),
    field("intensity", &yqlora::ChromaticAberration::intensity).range(0.0f, 1.0f)
)

YQLORA_RECORD(
    yqlora::LensDistortion,
    field("enabled", &yqlora::LensDistortion::enabled),
    field("intensity", &yqlora::LensDistortion::intensity).range(-1.0f, 1.0f),
    field("scale", &yqlora::LensDistortion::scale).range(0.5f, 2.0f)
)

YQLORA_RECORD(
    yqlora::LensFlare,
    field("enabled", &yqlora::LensFlare::enabled),
    field("intensity", &yqlora::LensFlare::intensity).range(0.0f, 10.0f),
    field("threshold", &yqlora::LensFlare::threshold).min(0.0f),
    field("ghosts", &yqlora::LensFlare::ghosts).range(0.0f, static_cast<float>(yqlora::kMaxFlareGhosts)),
    field("spacing", &yqlora::LensFlare::spacing).range(0.0f, 1.0f),
    field("haloWidth", &yqlora::LensFlare::haloWidth).range(0.0f, 1.0f),
    field("haloIntensity", &yqlora::LensFlare::haloIntensity).range(0.0f, 1.0f),
    field("chromaticShift", &yqlora::LensFlare::chromaticShift).range(0.0f, 0.1f),
    field("starburst", &yqlora::LensFlare::starburst)
)

YQLORA_RECORD(
    yqlora::LensDirt,
    field("enabled", &yqlora::LensDirt::enabled),
    field("intensity", &yqlora::LensDirt::intensity).range(0.0f, 10.0f),
    field("texture", &yqlora::LensDirt::texture)
)

YQLORA_RECORD(
    yqlora::LightShafts,
    field("enabled", &yqlora::LightShafts::enabled),
    field("intensity", &yqlora::LightShafts::intensity).range(0.0f, 10.0f),
    field("length", &yqlora::LightShafts::length).range(0.0f, 1.0f),
    field("decay", &yqlora::LightShafts::decay).range(0.5f, 1.0f),
    field("tint", &yqlora::LightShafts::tint, PropertyHint::Color),
    field("samples", &yqlora::LightShafts::samples).range(8.0f, static_cast<float>(yqlora::kMaxShaftSamples))
)

YQLORA_RECORD(
    yqlora::ColorGrading,
    field("enabled", &yqlora::ColorGrading::enabled),
    field("temperature", &yqlora::ColorGrading::temperature).range(-yqlora::kMaxColorBalance, yqlora::kMaxColorBalance),
    field("tint", &yqlora::ColorGrading::tint).range(-yqlora::kMaxColorBalance, yqlora::kMaxColorBalance),
    field("postExposure", &yqlora::ColorGrading::postExposure).range(-5.0f, 5.0f),
    field("contrast", &yqlora::ColorGrading::contrast).range(0.0f, 2.0f),
    field("saturation", &yqlora::ColorGrading::saturation).range(0.0f, 2.0f),
    field("hueShift", &yqlora::ColorGrading::hueShift).range(-yqlora::kMaxHueShift, yqlora::kMaxHueShift),
    field("lift", &yqlora::ColorGrading::lift).range(-1.0f, 1.0f),
    field("gamma", &yqlora::ColorGrading::gamma).range(0.1f, 4.0f),
    field("gain", &yqlora::ColorGrading::gain).range(0.0f, 4.0f),
    field("curve", &yqlora::ColorGrading::curve),
    field("lut", &yqlora::ColorGrading::lut),
    field("lutIntensity", &yqlora::ColorGrading::lutIntensity).range(0.0f, 1.0f)
)

YQLORA_RECORD(
    yqlora::Outline,
    field("enabled", &yqlora::Outline::enabled),
    field("intensity", &yqlora::Outline::intensity).range(0.0f, 1.0f),
    field("color", &yqlora::Outline::color, PropertyHint::Color),
    field("width", &yqlora::Outline::width).range(1.0f, static_cast<float>(yqlora::kMaxOutlineWidth)),
    field("depthThreshold", &yqlora::Outline::depthThreshold).range(0.001f, 1.0f),
    field("normalThreshold", &yqlora::Outline::normalThreshold, PropertyHint::Angle).range(1.0f, 180.0f),
    field("fadeStart", &yqlora::Outline::fadeStart).min(0.0f),
    field("fadeEnd", &yqlora::Outline::fadeEnd).min(0.0f)
)

YQLORA_RECORD(
    yqlora::Posterize,
    field("enabled", &yqlora::Posterize::enabled),
    field("intensity", &yqlora::Posterize::intensity).range(0.0f, 1.0f),
    field("bands", &yqlora::Posterize::bands)
        .range(static_cast<float>(yqlora::kMinPosterizeBands), static_cast<float>(yqlora::kMaxPosterizeBands)),
    field("colorSpace", &yqlora::Posterize::colorSpace)
)

YQLORA_RECORD(
    yqlora::Pixelate,
    field("enabled", &yqlora::Pixelate::enabled),
    field("size", &yqlora::Pixelate::size).range(1.0f, static_cast<float>(yqlora::kMaxPixelSize))
)

YQLORA_RECORD(
    yqlora::PostProcessEffect,
    field("material", &yqlora::PostProcessEffect::material)
        .resource(yqlora::kinds::kMaterial, yqlora::uses::kPostMaterial),
    field("point", &yqlora::PostProcessEffect::point),
    field("order", &yqlora::PostProcessEffect::order),
    field("intensity", &yqlora::PostProcessEffect::intensity).range(0.0f, 1.0f)
)

YQLORA_RECORD(
    yqlora::PostProcessEffects,
    field("autoExposure", &yqlora::PostProcessEffects::autoExposure),
    field("bloom", &yqlora::PostProcessEffects::bloom),
    field("antialiasing", &yqlora::PostProcessEffects::antialiasing),
    field("ambientOcclusion", &yqlora::PostProcessEffects::ambientOcclusion),
    field("volumetricFog", &yqlora::PostProcessEffects::volumetricFog),
    field("depthOfField", &yqlora::PostProcessEffects::depthOfField),
    field("motionBlur", &yqlora::PostProcessEffects::motionBlur),
    field("vignette", &yqlora::PostProcessEffects::vignette),
    field("filmGrain", &yqlora::PostProcessEffects::filmGrain),
    field("chromaticAberration", &yqlora::PostProcessEffects::chromaticAberration),
    field("lensDistortion", &yqlora::PostProcessEffects::lensDistortion),
    field("lensFlare", &yqlora::PostProcessEffects::lensFlare),
    field("lensDirt", &yqlora::PostProcessEffects::lensDirt),
    field("lightShafts", &yqlora::PostProcessEffects::lightShafts),
    field("colorGrading", &yqlora::PostProcessEffects::colorGrading),
    field("outline", &yqlora::PostProcessEffects::outline),
    field("posterize", &yqlora::PostProcessEffects::posterize),
    field("pixelate", &yqlora::PostProcessEffects::pixelate),
    field("custom", &yqlora::PostProcessEffects::custom)
)

YQLORA_RECORD(
    yqlora::PostProcessSettings,
    field("effects", &yqlora::PostProcessSettings::effects),
    field("overrides", &yqlora::PostProcessSettings::overrides)
)
