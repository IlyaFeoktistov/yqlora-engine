// Тени источников (ShadowPass в C++): каскады солнца и атлас плиток
// точечных и прожекторов. Hard - одно сравнение глубины (с линейным
// сэмплером - по четырём текселям), Soft - полутень по размеру источника
// (PCSS): средняя глубина заслоняющих вокруг точки, из неё ширина полутени,
// затем фильтр такой ширины. Отсчёты лежат на диске Фогеля (золотой угол),
// повёрнутом по пикселю: ровно при любом их числе и без полос.
#ifndef YQLORA_SHADOWS_GLSL
#define YQLORA_SHADOWS_GLSL

#include <yqlora/brdf.glsl>
#include <yqlora/uniforms.glsl>

// Повторяют константы FrameData.hpp.
#define YQLORA_MAX_SHADOW_CASCADES 4
#define YQLORA_MAX_SHADOW_TILES 16
#define YQLORA_SHADOW_ATLAS_COLUMNS 4
#define YQLORA_SHADOW_NEAR 0.05
#define YQLORA_SHADOW_HARD 1
#define YQLORA_SHADOW_SOFT 2

// Повторяет ShadowUniforms в EngineUniforms.hpp.
layout(set = 1, binding = 3, std140) uniform Shadows {
    mat4 cascadeMatrices[YQLORA_MAX_SHADOW_CASCADES];
    mat4 tileMatrices[YQLORA_MAX_SHADOW_TILES];
    vec4 cascadeSplits;
    vec4 cascadeWidths;
    vec4 cascadeDepthRanges;
    vec3 cameraForward;
    int cascadeCount;
    int sunShadows;
    float sunShadowStrength;
    float sunShadowSoftness;
    float sunShadowBias;
    float sunShadowNormalBias;
    float sunSourceTangent;
    int blockerSamples;
    int filterSamples;
    float maxPenumbra;
    float cascadeSize;
    float tileSize;
    int showCascades;
    ivec4 punctualShadows[YQLORA_MAX_PUNCTUAL_LIGHTS];
    vec4 punctualShadowParams[YQLORA_MAX_PUNCTUAL_LIGHTS];
    vec4 punctualShadowSizes[YQLORA_MAX_PUNCTUAL_LIGHTS];
    // Камера, для которой построены каскады.
    vec3 cameraPosition;
} shadows;

layout(set = 1, binding = 4) uniform sampler2DShadow shadowCascades;
layout(set = 1, binding = 5) uniform sampler2D shadowCascadesDepth;
layout(set = 1, binding = 6) uniform sampler2DShadow shadowAtlas;
layout(set = 1, binding = 7) uniform sampler2D shadowAtlasDepth;

// Доля дальнего края каскада, где он смешивается со следующим, а последний -
// гаснет до "без тени".
const float YQLORA_CASCADE_BLEND = 0.1;
const float YQLORA_GOLDEN_ANGLE = 2.39996323;

// Место карты в общей текстуре: угол и размер в координатах текстуры.
struct ShadowRect {
    vec2 origin;
    float size;
    // Тексель общей текстуры в её координатах.
    float texel;
};

// Отсчёт index из count на единичном диске, повёрнутом на rotation.
vec2 vogelDisc(int index, int count, float rotation)
{
    float radius = sqrt((float(index) + 0.5) / float(count));
    float angle = float(index) * YQLORA_GOLDEN_ANGLE + rotation;

    return radius * vec2(cos(angle), sin(angle));
}

// Поворот диска по пикселю: шум с градиентом между соседями (Jimenez,
// 2014), со сдвигом по фазе дрожания TAA - каждый кадр другой, и TAA
// усредняет рябь полутени. Освещение собирается и в вершинной стадии, где
// пикселя нет.
const float YQLORA_NOISE_PHASE_OFFSET = 5.588238;

float shadowRotation()
{
#ifdef YQLORA_FRAGMENT
    vec2 pixel = gl_FragCoord.xy + YQLORA_NOISE_PHASE_OFFSET * float(view.noisePhase);

    return 6.28318531 * fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
#else
    return 0.0;
#endif
}

// Точка карты uv (0..1 внутри карты) в координатах общей текстуры, не ближе
// полутекселя к краю карты: фильтр не заходит на соседнюю.
vec2 shadowUv(ShadowRect rect, vec2 uv)
{
    vec2 inside = rect.origin + uv * rect.size;
    float margin = rect.texel * 0.5;

    return clamp(inside, rect.origin + margin, rect.origin + rect.size - margin);
}

// Расстояние от источника по глубине карты перспективной плитки (0..1).
float shadowLinearDepth(float depth, float far)
{
    return YQLORA_SHADOW_NEAR * far / (far - depth * (far - YQLORA_SHADOW_NEAR));
}

// Как полутень растёт с зазором между заслоняющим и приёмником: у солнца
// (ортогональная карта) линейно по глубине, у точечных и прожекторов - по
// расстояниям от источника.
struct PenumbraCone {
    bool perspective;
    // Половина ширины полутени в долях карты: на единицу глубины карты у
    // солнца, на единицу (приёмник - заслоняющий) / заслоняющий у остальных.
    float scale;
    // Дальность плитки (для расстояния по глубине) и расстояние до приёмника.
    float far;
    float receiverDistance;
    // Наименьший радиус фильтра - полтекселя карты.
    float minRadius;
};

// Половина ширины полутени (доля карты) от заслоняющего на глубине blocker
// для приёмника на глубине depth.
float penumbraRadius(PenumbraCone cone, float depth, float blocker)
{
    if (!cone.perspective) {
        return cone.scale * (depth - blocker);
    }
    float blockerDistance = shadowLinearDepth(blocker, cone.far);

    return cone.scale * (cone.receiverDistance - blockerDistance) / blockerDistance;
}

// Доля шага между соседними отсчётами диска Фогеля, которая прощается
// конусу заслоняющего: отсчёты редкие, и узкий конус низкого заслоняющего
// иначе проходит между ними - край тени пропадает. В полной тени
// заслоняющий находит отсчёт в самой точке.
const float YQLORA_BLOCKER_CONE_SLACK = 0.5;

// Средняя глубина заслоняющих в радиусе radius (доля карты) вокруг uv,
// приведённая к точке uv; отрицательная - заслоняющих нет. Каждый отсчёт
// сравнивается с глубиной плоскости поверхности под ним (receiverSlope).
// Заслоняющий считается, только если точка в его конусе полутени: высокая
// стена в метре от ног не раздувает их полутень.
float findBlockers(
    sampler2D depthMap,
    ShadowRect rect,
    vec2 uv,
    float depth,
    vec2 receiverSlope,
    float radius,
    float rotation,
    PenumbraCone cone
)
{
    // Шаг между соседними отсчётами: на каждый приходится площадь круга / их число.
    float spacing = radius * sqrt(YQLORA_PI / float(shadows.blockerSamples));
    float slack = max(spacing * YQLORA_BLOCKER_CONE_SLACK, cone.minRadius);
    float sum = 0.0;
    int found = 0;
    float center = texture(depthMap, shadowUv(rect, uv)).r;
    if (center < depth) {
        sum += center;
        ++found;
    }
    for (int i = 0; i < shadows.blockerSamples; ++i) {
        vec2 offset = vogelDisc(i, shadows.blockerSamples, rotation) * radius;
        float planeShift = dot(receiverSlope, offset);
        float stored = texture(depthMap, shadowUv(rect, uv + offset)).r;
        float blocker = stored - planeShift;
        if (blocker < depth && length(offset) <= penumbraRadius(cone, depth, blocker) + slack) {
            sum += blocker;
            ++found;
        }
    }

    return found > 0 ? sum / float(found) : -1.0;
}

// Доля света, дошедшего до точки: среднее сравнений на диске радиуса radius,
// каждое - с глубиной плоскости поверхности под отсчётом.
float filterShadow(
    sampler2DShadow map,
    ShadowRect rect,
    vec2 uv,
    float depth,
    vec2 receiverSlope,
    float radius,
    float rotation
)
{
    float lit = 0.0;
    for (int i = 0; i < shadows.filterSamples; ++i) {
        vec2 offset = vogelDisc(i, shadows.filterSamples, rotation) * radius;
        lit += texture(map, vec3(shadowUv(rect, uv + offset), depth + dot(receiverSlope, offset)));
    }

    return lit / float(shadows.filterSamples);
}

// Наклон плоскости поверхности в карте (receiver plane depth bias): на
// сколько меняется глубина карты на единицу uv вдоль каждой оси. Без него
// широкий диск на поверхности почти вдоль лучей затеняет её саму полосами;
// общий сдвиг всего диска к свету вместо наклона теряет близкие
// заслоняющие (крыша над стеной, ноги на полу) - тень течёт шумом. Наклон
// ограничен YQLORA_SHADOW_MAX_SLOPE метров глубины на метр карты: вдоль
// самих лучей плоскость вырождается.
const float YQLORA_SHADOW_MAX_SLOPE = 4.0;
const float YQLORA_SHADOW_MIN_DETERMINANT = 1e-12;
// Квадрат длины cross(normal, toLight), ниже которого поверхность лицом к
// свету и наклона нет.
const float YQLORA_SHADOW_FACING_EPSILON = 1e-8;
const float YQLORA_SHADOW_MIN_UV_PER_METER = 1e-6;

vec2 receiverPlaneSlope(mat4 matrix, vec3 position, vec3 normal, vec3 toLight)
{
    vec4 clip = matrix * vec4(position, 1.0);
    vec3 rowW = vec3(matrix[0][3], matrix[1][3], matrix[2][3]);
    // Производные u, v и глубины карты по точке мира (u = x / w * 0.5 + 0.5).
    float invW = 1.0 / clip.w;
    vec3 rowU = 0.5 * (vec3(matrix[0][0], matrix[1][0], matrix[2][0]) - clip.x * invW * rowW) * invW;
    vec3 rowV = 0.5 * (vec3(matrix[0][1], matrix[1][1], matrix[2][1]) - clip.y * invW * rowW) * invW;
    vec3 rowZ = (vec3(matrix[0][2], matrix[1][2], matrix[2][2]) - clip.z * invW * rowW) * invW;

    // Две оси плоскости: поперёк лучей (по ней глубина почти не меняется) и
    // вдоль склона.
    vec3 across = cross(normal, toLight);
    if (dot(across, across) < YQLORA_SHADOW_FACING_EPSILON) {
        return vec2(0.0);
    }
    across = normalize(across);
    vec3 downhill = cross(normal, across);
    vec3 a = vec3(dot(rowU, across), dot(rowV, across), dot(rowZ, across));
    vec3 b = vec3(dot(rowU, downhill), dot(rowV, downhill), dot(rowZ, downhill));
    float determinant = a.x * b.y - a.y * b.x;
    if (abs(determinant) < YQLORA_SHADOW_MIN_DETERMINANT) {
        determinant = determinant < 0.0 ? -YQLORA_SHADOW_MIN_DETERMINANT : YQLORA_SHADOW_MIN_DETERMINANT;
    }
    vec2 slope = vec2(b.y * a.z - a.y * b.z, a.x * b.z - b.x * a.z) / determinant;

    // Предел: метры к свету на метр карты в единицах глубины и uv.
    float depthPerMeter = abs(dot(rowZ, toLight));
    float uvPerMeter = length(a.xy);
    float limit = YQLORA_SHADOW_MAX_SLOPE * depthPerMeter / max(uvPerMeter, YQLORA_SHADOW_MIN_UV_PER_METER);
    float length2 = dot(slope, slope);

    return length2 > limit * limit ? slope * (limit * inversesqrt(length2)) : slope;
}

// Предел радиуса полутени в долях карты, где на метр приходится perMeter
// карты: половина maxPenumbra (метры), не больше половины карты.
float shadowMaxRadius(float perMeter)
{
    return min(shadows.maxPenumbra * 0.5 * perMeter, 0.5);
}

// Каскад cascade: его место в карте каскадов (2 x 2, один каскад - вся карта).
ShadowRect cascadeRect(int cascade)
{
    int columns = shadows.cascadeCount > 1 ? 2 : 1;
    float size = 1.0 / float(columns);
    ShadowRect rect;
    rect.origin = vec2(float(cascade % columns), float(cascade / columns)) * size;
    rect.size = size;
    rect.texel = size / shadows.cascadeSize;

    return rect;
}

// Точка position в карте каскада cascade: uv внутри карты и глубина; false -
// вне каскада.
bool cascadeCoord(int cascade, vec3 position, out vec2 uv, out float depth)
{
    vec4 clip = shadows.cascadeMatrices[cascade] * vec4(position, 1.0);
    vec3 coord = clip.xyz / clip.w;
    uv = coord.xy * 0.5 + 0.5;
    depth = coord.z;

    return all(greaterThanEqual(uv, vec2(0.0))) && all(lessThanEqual(uv, vec2(1.0))) && coord.z <= 1.0;
}

// Свет солнца в точке по каскаду cascade (1 - не затенено).
float sunCascadeShadow(int cascade, vec3 position, vec3 normal, vec3 toLight)
{
    float width = shadows.cascadeWidths[cascade];
    float texelMeters = width / shadows.cascadeSize;
    vec3 shifted = position + normal * (shadows.sunShadowNormalBias * texelMeters)
                   + toLight * (shadows.sunShadowBias * texelMeters);
    vec2 uv;
    float depth;
    if (!cascadeCoord(cascade, shifted, uv, depth)) {
        return 1.0;
    }
    ShadowRect rect = cascadeRect(cascade);
    if (shadows.sunShadows != YQLORA_SHADOW_SOFT) {
        return texture(shadowCascades, vec3(shadowUv(rect, uv), depth));
    }

    // Доля карты на метр и предел полутени (в метрах) в долях карты: так
    // он один и тот же в любом каскаде и при любом размере карты.
    float perMeter = 1.0 / width;
    float maxRadius = shadowMaxRadius(perMeter);
    float rotation = shadowRotation();
    vec2 receiverSlope = receiverPlaneSlope(shadows.cascadeMatrices[cascade], shifted, normal, toLight);
    PenumbraCone cone;
    cone.perspective = false;
    // Зазор в метрах - глубина на её диапазон, полутень - 2 tg * зазор.
    cone.scale = shadows.sunSourceTangent * shadows.sunShadowSoftness * shadows.cascadeDepthRanges[cascade]
                 * perMeter;
    cone.far = 0.0;
    cone.receiverDistance = 0.0;
    cone.minRadius = 0.5 / shadows.cascadeSize;
    float blocker = findBlockers(shadowCascadesDepth, rect, uv, depth, receiverSlope, maxRadius, rotation, cone);
    if (blocker < 0.0) {
        return 1.0;
    }
    float radius = clamp(penumbraRadius(cone, depth, blocker), cone.minRadius, maxRadius);

    return filterShadow(shadowCascades, rect, uv, depth, receiverSlope, radius, rotation);
}

// Каскад точки по глубине вида; cascadeCount - дальше теней.
int shadowCascadeOf(vec3 position)
{
    float depth = dot(position - shadows.cameraPosition, shadows.cameraForward);
    int cascade = 0;
    while (cascade < shadows.cascadeCount && depth > shadows.cascadeSplits[cascade]) {
        ++cascade;
    }

    return cascade;
}

// Отладочный вид каскадов: цвет каскада точки, вне каскадов и без отладки - белый.
vec3 shadowCascadeTint(vec3 position)
{
    const vec3 tints[YQLORA_MAX_SHADOW_CASCADES] = vec3[](
        vec3(1.0, 0.3, 0.3), vec3(0.3, 1.0, 0.3), vec3(0.3, 0.3, 1.0), vec3(1.0, 1.0, 0.3)
    );
    int cascade = shadowCascadeOf(position);

    return shadows.showCascades != 0 && cascade < shadows.cascadeCount ? tints[cascade] : vec3(1.0);
}

// Свет солнца в точке: каскад по глубине вида, на краю каскада - смесь со
// следующим, у дальности теней - плавно без тени.
float sunShadow(vec3 position, vec3 normal, vec3 toLight)
{
    if (shadows.sunShadows == 0 || shadows.cascadeCount == 0 || object.receiveShadows == 0) {
        return 1.0;
    }
    float depth = dot(position - shadows.cameraPosition, shadows.cameraForward);
    int cascade = shadowCascadeOf(position);
    if (cascade >= shadows.cascadeCount) {
        return 1.0;
    }
    float splitNear = cascade == 0 ? 0.0 : shadows.cascadeSplits[cascade - 1];
    float splitFar = shadows.cascadeSplits[cascade];
    float blendStart = mix(splitNear, splitFar, 1.0 - YQLORA_CASCADE_BLEND);
    float blend = clamp((depth - blendStart) / (splitFar - blendStart), 0.0, 1.0);

    float lit = sunCascadeShadow(cascade, position, normal, toLight);
    if (blend > 0.0) {
        float next = cascade + 1 < shadows.cascadeCount ? sunCascadeShadow(cascade + 1, position, normal, toLight)
                                                         : 1.0;
        lit = mix(lit, next, blend);
    }

    return mix(1.0, lit, shadows.sunShadowStrength);
}

// Свет солнца в точке воздуха (объёмный туман): одно сравнение в каскаде по
// глубине вида, без смещений поверхности и без полутени - туман и так
// мягкий.
float sunShadowInAir(vec3 position)
{
    if (shadows.sunShadows == 0 || shadows.cascadeCount == 0) {
        return 1.0;
    }
    int cascade = shadowCascadeOf(position);
    vec2 uv;
    float depth;
    if (cascade >= shadows.cascadeCount || !cascadeCoord(cascade, position, uv, depth)) {
        return 1.0;
    }
    float lit = texture(shadowCascades, vec3(shadowUv(cascadeRect(cascade), uv), depth));

    return mix(1.0, lit, shadows.sunShadowStrength);
}

// Плитка атласа, в которую смотрит точечный или прожектор номер light для
// точки на fromLight от него: у точечного - грань куба по наибольшей оси, в
// порядке +X, -X, +Y, -Y, +Z, -Z.
int punctualTile(int light, vec3 fromLight)
{
    int tile = shadows.punctualShadows[light].x;
    if (frame.punctualLights[light].angleScale == 0.0) {
        vec3 axis = abs(fromLight);
        if (axis.x >= axis.y && axis.x >= axis.z) {
            tile += fromLight.x > 0.0 ? 0 : 1;
        } else if (axis.y >= axis.z) {
            tile += fromLight.y > 0.0 ? 2 : 3;
        } else {
            tile += fromLight.z > 0.0 ? 4 : 5;
        }
    }

    return tile;
}

// Точка position в плитке tile атласа: её место в атласе, uv внутри плитки
// и глубина; false - вне плитки.
bool tileCoord(int tile, vec3 position, out ShadowRect rect, out vec2 uv, out float depth)
{
    vec4 clip = shadows.tileMatrices[tile] * vec4(position, 1.0);
    vec3 coord = clip.xyz / clip.w;
    uv = coord.xy * 0.5 + 0.5;
    depth = coord.z;
    float tileShare = 1.0 / float(YQLORA_SHADOW_ATLAS_COLUMNS);
    rect.origin = vec2(float(tile % YQLORA_SHADOW_ATLAS_COLUMNS), float(tile / YQLORA_SHADOW_ATLAS_COLUMNS))
                  * tileShare;
    rect.size = tileShare;
    rect.texel = tileShare / shadows.tileSize;

    return clip.w > 0.0 && all(greaterThanEqual(uv, vec2(0.0))) && all(lessThanEqual(uv, vec2(1.0)))
           && coord.z <= 1.0;
}

// Свет точечного или прожектора номер light (в punctualLights) в точке
// воздуха (объёмный туман): одно сравнение в его плитке, без смещений.
float punctualShadowInAir(int light, vec3 position, vec3 lightPosition)
{
    if (shadows.punctualShadows[light].x < 0) {
        return 1.0;
    }
    ShadowRect rect;
    vec2 uv;
    float depth;
    if (!tileCoord(punctualTile(light, position - lightPosition), position, rect, uv, depth)) {
        return 1.0;
    }
    float lit = texture(shadowAtlas, vec3(shadowUv(rect, uv), depth));

    return mix(1.0, lit, shadows.punctualShadowParams[light].x);
}

// Свет точечного или прожектора номер light (в punctualLights) в точке.
float punctualShadow(int light, vec3 position, vec3 normal, vec3 lightPosition)
{
    ivec4 info = shadows.punctualShadows[light];
    if (info.x < 0 || object.receiveShadows == 0) {
        return 1.0;
    }
    vec4 params = shadows.punctualShadowParams[light];
    vec4 sizes = shadows.punctualShadowSizes[light];
    vec3 fromLight = position - lightPosition;
    int tile = punctualTile(light, fromLight);
    float distanceToLight = length(fromLight);
    vec3 toLight = -fromLight / max(distanceToLight, 0.0001);
    // Тексель плитки в метрах на этом расстоянии.
    float texelMeters = 2.0 * distanceToLight / (sizes.y * shadows.tileSize);
    vec3 shifted = position + normal * (params.w * texelMeters) + toLight * (params.z * texelMeters);
    ShadowRect rect;
    vec2 uv;
    float depth;
    if (!tileCoord(tile, shifted, rect, uv, depth)) {
        return 1.0;
    }

    float lit;
    if (info.y != YQLORA_SHADOW_SOFT) {
        lit = texture(shadowAtlas, vec3(shadowUv(rect, uv), depth));
    } else {
        float receiverDistance = shadowLinearDepth(depth, sizes.z);
        // Доля плитки на метр на расстоянии точки.
        float perMeter = sizes.y / (2.0 * receiverDistance);
        float maxRadius = shadowMaxRadius(perMeter);
        float rotation = shadowRotation();
        vec2 receiverSlope = receiverPlaneSlope(shadows.tileMatrices[tile], shifted, normal, toLight);
        PenumbraCone cone;
        cone.perspective = true;
        // Полутень растёт с расстоянием от заслоняющего и с размером источника.
        cone.scale = sizes.x * params.y * perMeter;
        cone.far = sizes.z;
        cone.receiverDistance = receiverDistance;
        cone.minRadius = 0.5 / shadows.tileSize;
        float blocker = findBlockers(shadowAtlasDepth, rect, uv, depth, receiverSlope, maxRadius, rotation, cone);
        if (blocker < 0.0) {
            return 1.0;
        }
        float radius = clamp(penumbraRadius(cone, depth, blocker), cone.minRadius, maxRadius);
        lit = filterShadow(shadowAtlas, rect, uv, depth, receiverSlope, radius, rotation);
    }

    return mix(1.0, lit, params.x);
}

#endif
