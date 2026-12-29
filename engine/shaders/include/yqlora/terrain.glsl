// Ландшафт (Terrain): шейдер, подключивший этот файл, рисует его. Вершины -
// сетка четверти узла (TerrainInstance), высоты из карты высот; у конца
// дальности своего уровня вершины сходятся к сетке уровня выше, поэтому
// соседние уровни стыкуются без щелей. Фрагмент берёт нормаль из высот,
// дыры отбрасывает, слои смешивает по весам и высоте (terrainSurface).
// Раскладка блока Terrain - TerrainUniforms в EngineUniforms.hpp.
#ifndef YQLORA_TERRAIN_GLSL
#define YQLORA_TERRAIN_GLSL

#include <yqlora/standard.glsl>

#define YQLORA_MAX_TERRAIN_LEVELS 8
#define YQLORA_MAX_TERRAIN_LAYERS 8
// Квадов сетки четверти узла на сторону (kTerrainQuadrantGrid).
#define YQLORA_TERRAIN_QUADRANT_GRID 16.0

layout(set = 3, binding = 6, std140) uniform Terrain {
    // x - сторона в метрах, y - клеток сетки высот на сторону, z - нижняя
    // высота, w - от нижней до верхней высоты, метры.
    vec4 size;
    // xyz - камера, по которой выбраны уровни, в осях ландшафта.
    vec4 lodCamera;
    // По уровням: x - где вершины начинают сходиться к уровню выше, y - где
    // сошлись, метры от камеры уровней.
    vec4 morph[YQLORA_MAX_TERRAIN_LEVELS];
    // Слой атласа (terrainLayerAlbedo и др.) канала весов i: layers[i / 4][i % 4];
    // -1 - слоя нет.
    ivec4 layers[2];
    // Сторона повтора текстур слоя, метры.
    vec4 tiling[2];
    // 1 - слой проецируется с трёх сторон.
    ivec4 triplanar[2];
    int layerCount;
} terrain;

// Карты ландшафта: высоты 0..1 на диапазон, дыры (больше 0.5 - дыра) - по
// отсчётам; веса слоёв 0..3 и 4..7 по каналам.
layout(set = 3, binding = 7) uniform sampler2D terrainHeights;
layout(set = 3, binding = 8) uniform sampler2D terrainHoles;
layout(set = 3, binding = 9) uniform sampler2D terrainWeights0;
layout(set = 3, binding = 10) uniform sampler2D terrainWeights1;
// Слои всех ландшафтов кадра (TerrainLayerAtlas): цвет, нормали (xy),
// маска (r - затенение, g - шероховатость, b - высота).
layout(set = 0, binding = 15) uniform sampler2DArray terrainLayerAlbedo;
layout(set = 0, binding = 16) uniform sampler2DArray terrainLayerNormal;
layout(set = 0, binding = 17) uniform sampler2DArray terrainLayerMask;

// Текстурные координаты отсчётов в точке local (x, z ландшафта, метры):
// отсчёт i - в середине i-го текселя.
vec2 terrainSampleUv(vec2 local)
{
    float samples = terrain.size.y + 1.0;

    return (local / terrain.size.x * terrain.size.y + 0.5) / samples;
}

// Высота ландшафта в точке local, метры (между отсчётами - по прямой).
float terrainHeightAt(vec2 local)
{
    return terrain.size.z + textureLod(terrainHeights, terrainSampleUv(local), 0.0).r * terrain.size.w;
}

#ifdef YQLORA_VERTEX

// xy - угол четверти, z - её сторона, w - уровень.
layout(location = YQLORA_TERRAIN_QUADRANT_LOCATION) in vec4 aTerrainQuadrant;

// Вершина ландшафта: x и z вершины сетки (0..1 в aPosition.xz) по четверти,
// схождение к уровню выше по расстоянию до камеры уровней, высота из карты.
// vUv0 - доля ландшафта (0..1), vNormal - вверх (точная нормаль - во
// фрагменте), vTangent - вдоль +X ландшафта.
void terrainVertex()
{
    vec2 grid = aPosition.xz * YQLORA_TERRAIN_QUADRANT_GRID;
    float spacing = aTerrainQuadrant.z / YQLORA_TERRAIN_QUADRANT_GRID;
    vec2 local = aTerrainQuadrant.xy + grid * spacing;
    vec2 range = terrain.morph[int(aTerrainQuadrant.w)].xy;
    float distanceToCamera = distance(vec3(local.x, terrainHeightAt(local), local.y), terrain.lodCamera.xyz);
    float morph = clamp((distanceToCamera - range.x) / max(range.y - range.x, 0.0001), 0.0, 1.0);
    // Нечётные вершины уходят к чётной соседке: при morph = 1 сетка - как у
    // уровня выше.
    local -= fract(grid * 0.5) * 2.0 * spacing * morph;
    vec4 world = object.model * vec4(local.x, terrainHeightAt(local), local.y, 1.0);
    vWorldPosition = world.xyz;
    vNormal = mat3(object.normalMatrix) * vec3(0.0, 1.0, 0.0);
    vUv0 = local / terrain.size.x;
    vTangent = vec4(mat3(object.model) * vec3(1.0, 0.0, 0.0), 1.0);
    gl_Position = view.viewProjection * world;
#ifdef YQLORA_VELOCITY
    vCurrentClip = view.unjitteredViewProjection * world;
    vPreviousClip = view.previousViewProjection * object.previousModel
                    * vec4(local.x, terrainHeightAt(local), local.y, 1.0);
#endif
}

#endif

#ifdef YQLORA_FRAGMENT

// Точка фрагмента в осях ландшафта (x, z), метры.
vec2 terrainLocal()
{
    return vUv0 * terrain.size.x;
}

// Дыра: фрагмент отбрасывается. Край дыры - по карте дыр между отсчётами,
// поэтому он ровный, а не лесенкой клеток.
void terrainClipHoles()
{
    if (texture(terrainHoles, terrainSampleUv(terrainLocal())).r > 0.5) {
        discard;
    }
}

// Нормаль ландшафта в мире по высотам вокруг точки (шаг - клетка).
vec3 terrainNormal()
{
    vec2 local = terrainLocal();
    float cell = terrain.size.x / terrain.size.y;
    float left = terrainHeightAt(local - vec2(cell, 0.0));
    float right = terrainHeightAt(local + vec2(cell, 0.0));
    float back = terrainHeightAt(local - vec2(0.0, cell));
    float front = terrainHeightAt(local + vec2(0.0, cell));
    vec3 normal = vec3(left - right, 2.0 * cell, back - front);

    return normalize(mat3(object.normalMatrix) * normal);
}

// Вес канала i (0..1).
float terrainWeight(int i, vec4 first, vec4 second)
{
    return i < 4 ? first[i] : second[i - 4];
}

// Слой канала i в точке: цвет, нормаль в мире и маска.
struct TerrainLayerSample {
    vec3 albedo;
    vec3 normal;
    vec3 mask;
};

// Карта нормалей (xy, +Y вверх) в касательном пространстве в нормаль мира
// по базису tangent, bitangent, normal.
vec3 terrainMappedNormal(vec3 sampled, vec3 tangent, vec3 bitangent, vec3 normal, float scale)
{
    vec2 xy = (sampled.xy * 2.0 - 1.0) * scale;
    float z = sqrt(max(1.0 - dot(xy, xy), 0.0));

    return normalize(tangent * xy.x + bitangent * xy.y + normal * z);
}

// Вдоль +X и +Z ландшафта, прижатые к нормали normal.
void terrainTangents(vec3 normal, out vec3 tangent, out vec3 bitangent)
{
    vec3 alongX = normalize(mat3(object.model) * vec3(1.0, 0.0, 0.0));
    tangent = normalize(alongX - normal * dot(normal, alongX));
    bitangent = cross(tangent, normal);
}

TerrainLayerSample terrainLayer(int i, vec3 normal, float normalScale)
{
    int slot = terrain.layers[i / 4][i % 4];
    float tiling = max(terrain.tiling[i / 4][i % 4], 0.0001);
    vec3 tangent;
    vec3 bitangent;
    terrainTangents(normal, tangent, bitangent);
    TerrainLayerSample result;
    if (terrain.triplanar[i / 4][i % 4] == 0) {
        vec3 uv = vec3(terrainLocal() / tiling, float(slot));
        result.albedo = texture(terrainLayerAlbedo, uv).rgb;
        result.mask = texture(terrainLayerMask, uv).rgb;
        result.normal = terrainMappedNormal(texture(terrainLayerNormal, uv).rgb, tangent, bitangent, normal, normalScale);

        return result;
    }
    // С трёх сторон: проекции на плоскости ландшафта YZ, XZ и XY, смешанные
    // по тому, куда смотрит нормаль; на ровном месте - одна сверху.
    vec2 local = terrainLocal();
    vec3 position = vec3(local.x, terrainHeightAt(local), local.y) / tiling;
    vec3 localNormal = normalize(transpose(mat3(object.model)) * normal);
    vec3 blend = pow(abs(localNormal), vec3(4.0));
    blend /= max(blend.x + blend.y + blend.z, 0.0001);
    vec3 uvX = vec3(position.zy, float(slot));
    vec3 uvY = vec3(position.xz, float(slot));
    vec3 uvZ = vec3(position.xy, float(slot));
    result.albedo = texture(terrainLayerAlbedo, uvX).rgb * blend.x + texture(terrainLayerAlbedo, uvY).rgb * blend.y
                    + texture(terrainLayerAlbedo, uvZ).rgb * blend.z;
    result.mask = texture(terrainLayerMask, uvX).rgb * blend.x + texture(terrainLayerMask, uvY).rgb * blend.y
                  + texture(terrainLayerMask, uvZ).rgb * blend.z;
    // Нормали каждой проекции - в своём базисе: оси плоскости и нормаль к ней.
    // Сторона оси - не sign(): у нормали строго вдоль другой оси он 0, и
    // normalize(0) дал бы NaN, который свечение и экспозиция разносят на
    // весь кадр.
    mat3 model = mat3(object.model);
    vec3 side = mix(vec3(-1.0), vec3(1.0), step(vec3(0.0), localNormal));
    vec3 axisX = normalize(model * vec3(side.x, 0.0, 0.0));
    vec3 axisY = normalize(model * vec3(0.0, side.y, 0.0));
    vec3 axisZ = normalize(model * vec3(0.0, 0.0, side.z));
    vec3 worldX = normalize(model * vec3(1.0, 0.0, 0.0));
    vec3 worldY = normalize(model * vec3(0.0, 1.0, 0.0));
    vec3 worldZ = normalize(model * vec3(0.0, 0.0, 1.0));
    vec3 normalX = terrainMappedNormal(texture(terrainLayerNormal, uvX).rgb, worldZ, worldY, axisX, normalScale);
    vec3 normalY = terrainMappedNormal(texture(terrainLayerNormal, uvY).rgb, worldX, worldZ, axisY, normalScale);
    vec3 normalZ = terrainMappedNormal(texture(terrainLayerNormal, uvZ).rgb, worldX, worldY, axisZ, normalScale);
    // Наклон каждой проекции переносится на нормаль поверхности.
    result.normal = normalize(normal + (normalX - axisX) * blend.x + (normalY - axisY) * blend.y
                              + (normalZ - axisZ) * blend.z);

    return result;
}

// Поверхность ландшафта в точке фрагмента: слои по весам, на границе слоёв
// выше тот, у кого в маске выше высота (heightBlend - ширина перехода, доля
// высоты: 0 - резко, 1 - плавно, по весам). normalScale усиливает наклон
// карт нормалей слоёв.
Surface terrainSurface(float heightBlend, float normalScale)
{
#ifndef YQLORA_SHADES_COLOR
    // Глубине и векторам движения слои не нужны, и атласа слоёв у этих
    // проходов нет.
    return defaultSurface(vWorldPosition, normalize(vNormal));
#else
    vec3 normal = terrainNormal();
    Surface surface = defaultSurface(vWorldPosition, normal);
    if (terrain.layerCount == 0) {
        return surface;
    }
    vec2 uv = terrainLocal() / terrain.size.x;
    vec4 first = texture(terrainWeights0, uv);
    vec4 second = texture(terrainWeights1, uv);
    TerrainLayerSample samples[YQLORA_MAX_TERRAIN_LAYERS];
    float strengths[YQLORA_MAX_TERRAIN_LAYERS];
    float highest = 0.0;
    for (int i = 0; i < terrain.layerCount; ++i) {
        float weight = terrainWeight(i, first, second);
        strengths[i] = 0.0;
        if (weight <= 0.0 || terrain.layers[i / 4][i % 4] < 0) {
            continue;
        }
        samples[i] = terrainLayer(i, normal, normalScale);
        strengths[i] = weight + samples[i].mask.b;
        highest = max(highest, strengths[i]);
    }
    float edge = max(heightBlend, 0.001);
    vec3 albedo = vec3(0.0);
    vec3 mask = vec3(0.0);
    vec3 blended = vec3(0.0);
    float total = 0.0;
    for (int i = 0; i < terrain.layerCount; ++i) {
        float share = strengths[i] > 0.0 ? max(strengths[i] - highest + edge, 0.0) : 0.0;
        if (share <= 0.0) {
            continue;
        }
        albedo += samples[i].albedo * share;
        mask += samples[i].mask * share;
        blended += samples[i].normal * share;
        total += share;
    }
    if (total <= 0.0) {
        return surface;
    }
    surface.baseColor = albedo / total;
    surface.occlusion = mask.r / total;
    surface.roughness = mask.g / total;
    surface.normal = normalize(blended);

    return surface;
#endif
}

#endif

#endif
