// Блоки движка по частоте смены: кадр, вид, объект. Раскладка std140
// повторяет структуры C++ (engine/internal/yqlora/render/EngineUniforms.hpp) и
// сверяется с ними при загрузке шейдера: имена полей и размеры массивов те же.
#ifndef YQLORA_UNIFORMS_GLSL
#define YQLORA_UNIFORMS_GLSL

#define YQLORA_MAX_DIRECTIONAL_LIGHTS 4
#define YQLORA_MAX_PUNCTUAL_LIGHTS 32
#define YQLORA_MAX_WIND_ZONES 8

struct DirectionalLight {
    // Куда свет идёт, единичный.
    vec3 direction;
    // Множитель света в объёмном тумане.
    float volumetric;
    // Освещённость в люксах по каналам.
    vec3 color;
};

// Точечный свет и прожектор. Конус - saturate(cos * angleScale + angleOffset),
// у точечного это всегда 1.
struct PunctualLight {
    vec3 position;
    float range;
    vec3 color;
    float angleScale;
    vec3 direction;
    float angleOffset;
    // Множитель света в объёмном тумане.
    float volumetric;
};

// Зона ветра (WindZone), её читает wind.glsl.
struct WindZone {
    mat4 localToWorld;
    mat4 worldToLocal;
    // Box: половина размера; Sphere: радиус.
    vec3 halfSize;
    float radius;
    // ZoneShapeType (zone.glsl).
    int type;
    float blendDistance;
    float speed;
    // 1 - дует от центра.
    int radial;
    float turbulence;
    float turbulenceScale;
    float gustStrength;
    float gustFrequency;
    float gustScale;
    int seed;
};

layout(set = 0, binding = 0, std140) uniform Frame {
    // Куда идёт свет солнца, единичный; без солнца hasSun = 0. Солнце -
    // directionalLights[0].
    vec3 sunDirection;
    int hasSun;
    // Освещённость от солнца в люксах по каналам, до атмосферы.
    vec3 sunColor;
    int directionalCount;
    int punctualCount;
    // Множитель света и отражений неба (Environment::ambientIntensity).
    float ambientIntensity;
    // Последний мип куба отражений: мип - шероховатость, умноженная на него.
    float environmentMaxMip;
    // Угловой радиус солнца в радианах: диск на небе.
    float sunAngularRadius;
    // Время игры, секунды (с её шкалой; на паузе стоит): волны, мерцание,
    // всё, что движется в шейдере.
    float time;
    // То же по часам, без шкалы времени игры: идёт и при замедлении, но не
    // на паузе.
    float unscaledTime;
    // time прошлого кадра: векторы движения вершин, которые двигает время.
    float previousTime;
    int windZoneCount;
    DirectionalLight directionalLights[YQLORA_MAX_DIRECTIONAL_LIGHTS];
    PunctualLight punctualLights[YQLORA_MAX_PUNCTUAL_LIGHTS];
    // Карта тени облаков (CloudsPass): xy - середина квадрата земли (x, z
    // мира), z - его сторона в метрах; w - 0, если карты нет.
    vec4 cloudShadow;
    // Сетка GI (gi.glsl): xyz - проба (0, 0, 0), w - множитель света; шаг
    // по осям; проб по осям (x = 0 - GI нет) и плиток в строке атласа.
    vec4 giOrigin;
    vec4 giSpacing;
    ivec4 giCounts;
    // Ветер сцены: глобальные зоны, затем ближние к камере.
    WindZone windZones[YQLORA_MAX_WIND_ZONES];
} frame;

layout(set = 1, binding = 0, std140) uniform View {
    mat4 viewProjection;
    // Из точки экрана в мир: по ней небо находит направление пикселя.
    mat4 inverseViewProjection;
    // Без дрожания проекции сглаживания (TAA) и её же прошлый кадр: по ним
    // вариант векторов движения находит сдвиг пикселя.
    mat4 unjitteredViewProjection;
    mat4 previousViewProjection;
    vec3 cameraPosition;
    // Сетка объёмного тумана вида (fog.glsl): метры и срезы; 0 срезов -
    // тумана нет.
    float fogDistance;
    int fogSlices;
    // Кадров вида подряд: шум, который усредняют прошлые кадры.
    int frame;
    // Номер точки дрожания TAA, без TAA - 0: шум, который меняется с ним,
    // усредняется по кадрам и не мерцает без TAA.
    int noisePhase;
} view;

// Экспозиция вида: текстура 1 x 1 с множителем яркости (ручная экспозиция
// камеры или подобранная автоэкспозицией), см. kExposureSlot в
// EngineUniforms.hpp.
layout(set = 1, binding = 8) uniform sampler2D viewExposure;

// Множитель экспозиции: всё, что пишется в HDR-цель, умножается на него.
float exposure()
{
    return texelFetch(viewExposure, ivec2(0), 0).r;
}

layout(set = 3, binding = 0, std140) uniform Object {
    mat4 model;
    // mat3 в std140 - три vec4, проще передавать mat4.
    mat4 normalMatrix;
    // Мировая матрица прошлого кадра (векторы движения).
    mat4 previousModel;
    // Меш экземплярами (YQLORA_INSTANCED): от точки fadeCamera.xyz
    // экземпляры сжимаются в ничто между fadeRange.x и fadeRange.y метров;
    // fadeRange.y <= 0 - не сжимаются.
    vec4 fadeCamera;
    vec2 fadeRange;
    // 0 - тени на объект не падают (MeshRenderer::receiveShadows).
    int receiveShadows;
    // Слой объекта битом: декали, в чьих слоях этот бит, ложатся на него
    // (decals.glsl); 0 - никакие.
    int layers;
    // Растворение уровня детализации (DrawItem::lodFade): больше 0 - уровень
    // проявляется, меньше 0 - растворяется, 0 - рисуется весь.
    float lodFade;
} object;

// Отбрасывает фрагмент, которого нет у уровня детализации в полосе
// растворения fade (DrawItem::lodFade). Порог - шум по пикселю экрана
// (interleaved gradient noise, Jimenez 2014), один у обоих уровней: вместе
// они закрывают каждый пиксель ровно один раз, а сглаживание по кадрам
// смешивает их в полупрозрачность. Без доли - discardLodFade() из
// instance.glsl: у экземпляров растворение своё.
void discardLodFadeAt(float fade)
{
#ifdef YQLORA_FRAGMENT
    if (fade != 0.0) {
        float threshold = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
        if ((fade > 0.0) != (threshold < abs(fade))) {
            discard;
        }
    }
#endif
}

#ifdef YQLORA_SKINNED
// Столько матриц влезает в наименьший блок uniform (16 КБ).
#define YQLORA_MAX_BONES 256

// Матрицы костей меша со скином: из пространства меша в пространство меша
// по позе костей (обратная мировая меша * мировая кости * обратная привязки),
// поэтому object.model по-прежнему ведёт меш в мир.
layout(set = 3, binding = 3, std140) uniform Skin {
    mat4 bones[YQLORA_MAX_BONES];
} skin;

#ifdef YQLORA_VELOCITY
// Те же матрицы в прошлом кадре: векторы движения гнущегося меша.
layout(set = 3, binding = 4, std140) uniform PreviousSkin {
    mat4 bones[YQLORA_MAX_BONES];
} previousSkin;
#endif
#endif

#endif
