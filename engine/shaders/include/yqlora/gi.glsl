// Живое глобальное освещение (GiPass): сетка проб объёма GI кадра. У каждой
// пробы в атласах - плитка освещённости (как ambientLight: яркость белой
// рассеивающей поверхности с такой нормалью) и плитка расстояний до стен
// (среднее и средний квадрат) по направлениям, обе в октаэдрической
// раскладке. Точка берёт восемь проб вокруг себя с весами по положению, по
// стороне поверхности и по видимости (Chebyshev по расстояниям), как в
// DDGI (Majercik и др., 2019): свет не протекает сквозь стены.
#ifndef YQLORA_GI_GLSL
#define YQLORA_GI_GLSL

#include <yqlora/occlusion.glsl>
#include <yqlora/uniforms.glsl>

layout(set = 0, binding = 9) uniform sampler2D giIrradiance;
layout(set = 0, binding = 10) uniform sampler2D giDistance;

// Стороны плиток атласов в текселях, как в GiPass.
const int YQLORA_GI_IRRADIANCE_TILE = 8;
const int YQLORA_GI_DISTANCE_TILE = 16;
// Сдвиг точки от поверхности к камере и по нормали, доля шага сетки:
// проба за самой поверхностью не должна её затенять.
const float YQLORA_GI_NORMAL_BIAS = 0.2;
const float YQLORA_GI_VIEW_BIAS = 0.4;
// Самый малый вес видимости: проба за стеной почти не берётся, но и не
// обнуляет всё, если других нет.
const float YQLORA_GI_MIN_VISIBILITY = 0.05;
// Вес меньше этого - проб вокруг нет, и точка остаётся со светом неба.
const float YQLORA_GI_MIN_WEIGHT = 1e-3;

bool giEnabled()
{
    return frame.giCounts.x > 0;
}

// Место в атласе (uv) направления direction в плитке пробы probe: плитки
// проб по порядку x, y, z, строками по frame.giCounts.w плиток.
vec2 giTileUv(sampler2D atlas, ivec3 probe, vec3 direction, int tile)
{
    vec2 size = vec2(textureSize(atlas, 0));
    int index = probe.x + frame.giCounts.x * (probe.y + frame.giCounts.y * probe.z);
    vec2 corner = vec2(index % frame.giCounts.w, index / frame.giCounts.w) * float(tile);
    // Только внутри плитки: линейная выборка не берёт соседнюю.
    vec2 inside = clamp((octahedralEncode(direction) * 0.5 + 0.5) * float(tile), vec2(0.5), vec2(float(tile) - 0.5));

    return (corner + inside) / size;
}

// Свет сетки в точке position с нормалью normal: rgb - как ambientLight(),
// a - доля, с которой он заменяет свет неба (0 вне сетки и без проб).
vec4 giIrradianceAt(vec3 position, vec3 normal, vec3 toView)
{
    if (!giEnabled()) {
        return vec4(0.0);
    }
    vec3 spacing = frame.giSpacing.xyz;
    vec3 counts = vec3(frame.giCounts.xyz);
    vec3 grid = (position - frame.giOrigin.xyz) / spacing;
    // Сетка действует и на полшага за крайние пробы (стены и потолок
    // комнаты, пробы которой стоят внутри неё), дальше за полшага - к свету
    // неба.
    vec3 inside = min(grid, counts - 1.0 - grid);
    float edge = clamp(min(inside.x, min(inside.y, inside.z)) * 2.0 + 2.0, 0.0, 1.0);
    if (edge <= 0.0) {
        return vec4(0.0);
    }
    float step = min(spacing.x, min(spacing.y, spacing.z));
    vec3 biased = position + (normal * YQLORA_GI_NORMAL_BIAS + toView * YQLORA_GI_VIEW_BIAS) * step;
    vec3 biasedGrid = clamp((biased - frame.giOrigin.xyz) / spacing, vec3(0.0), counts - 1.0);
    ivec3 base = min(ivec3(floor(biasedGrid)), frame.giCounts.xyz - 2);
    vec3 alpha = clamp(biasedGrid - vec3(base), 0.0, 1.0);

    vec3 sum = vec3(0.0);
    float weights = 0.0;
    for (int corner = 0; corner < 8; ++corner) {
        ivec3 offset = ivec3(corner & 1, (corner >> 1) & 1, (corner >> 2) & 1);
        ivec3 probe = base + offset;
        vec3 probePosition = frame.giOrigin.xyz + vec3(probe) * spacing;
        vec3 trilinear = mix(1.0 - alpha, alpha, vec3(offset));
        float weight = trilinear.x * trilinear.y * trilinear.z;
        vec3 toProbe = probePosition - position;
        float toProbeLength = length(toProbe);
        vec3 toProbeDirection = toProbeLength > 0.0 ? toProbe / toProbeLength : normal;
        // Проба за поверхностью весит меньше.
        float facing = (dot(toProbeDirection, normal) + 1.0) * 0.5;
        weight *= facing * facing + YQLORA_GI_MIN_VISIBILITY;
        // Видимость: дальше средней стены в этом направлении - вероятно,
        // за стеной.
        vec3 fromProbe = biased - probePosition;
        float distanceToProbe = length(fromProbe);
        vec2 moments = texture(giDistance, giTileUv(giDistance, probe, fromProbe / max(distanceToProbe, 1e-4), YQLORA_GI_DISTANCE_TILE)).rg;
        if (distanceToProbe > moments.x) {
            float variance = abs(moments.y - moments.x * moments.x);
            float beyond = distanceToProbe - moments.x;
            float chebyshev = variance / (variance + beyond * beyond);
            weight *= max(chebyshev * chebyshev * chebyshev, YQLORA_GI_MIN_VISIBILITY);
        }
        vec4 irradiance = texture(giIrradiance, giTileUv(giIrradiance, probe, normal, YQLORA_GI_IRRADIANCE_TILE));
        // Проба, которую ещё не сняли, не берётся.
        weight *= irradiance.a;
        sum += irradiance.rgb * weight;
        weights += weight;
    }
    if (weights < YQLORA_GI_MIN_WEIGHT) {
        return vec4(0.0);
    }

    return vec4(sum / weights * frame.giOrigin.w, edge);
}

#endif
