#version 450

// Блики объектива (John Chapman, "Pseudo Lens Flare", 2013): кадр
// отражается через середину, и яркое выше порога собирается в нескольких
// точках вдоль линии к середине (блики) и на кольце вокруг неё (ореол), с
// небольшим расхождением цветов. Блик яркой точки лежит на линии через
// неё и середину кадра, по другую сторону.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D source;

// Повторяет FlareUniforms в LensPass.cpp.
layout(set = 2, binding = 1, std140) uniform Flare {
    float threshold;
    float spacing;
    float haloWidth;
    float chromaticShift;
    float intensity;
    float aspect;
    int ghosts;
    float haloIntensity;
} flare;

layout(location = 0) out vec4 fragColor;

// Расстояние от середины до угла кадра в долях стороны.
const float kCornerDistance = 0.70710678;
// Чем больше, тем сильнее блики гаснут к краям кадра.
const float kEdgeFalloff = 10.0;

// Призрак - малая доля света источника: стёкла объектива отражают доли
// процента. Яркость выше порога сжата сверху, поэтому солнце (в тысячи раз
// ярче белого) даёт заметный, но не сплошь белый блик, а огонь и лампы -
// почти никакого.
const float kGhostShare = 0.0005;
const float kSourceSoftLimit = 2000.0;
// Ореол расходится цветами слабее бликов: радужное кольцо вокруг яркого
// источника не перебивает сам источник.
const float kHaloChromaticShare = 0.25;

vec3 bright(vec2 uv)
{
    vec3 above = max(texture(source, uv).rgb - flare.threshold, vec3(0.0));

    return above / (1.0 + above / kSourceSoftLimit) * kGhostShare;
}

vec3 chromatic(vec2 uv, vec2 direction, float colorShift)
{
    vec2 shift = direction * colorShift;

    return vec3(bright(uv + shift).r, bright(uv).g, bright(uv - shift).b);
}

float edgeWeight(vec2 uv)
{
    return pow(max(1.0 - length(vec2(0.5) - uv) / kCornerDistance, 0.0), kEdgeFalloff);
}

void main()
{
    vec2 uv = vec2(1.0) - vUv;
    vec2 toCenter = (vec2(0.5) - uv) * flare.spacing;
    vec2 direction = length(toCenter) > 1e-6 ? normalize(toCenter) : vec2(0.0);
    vec3 result = vec3(0.0);
    for (int i = 0; i < flare.ghosts; ++i) {
        // Блик i - кадр, сжатый к середине в scale раз: источник в нём
        // увеличен в 1 / scale раз, и его свет растекается по площади в
        // 1 / scale^2 больше. Иначе блик со scale около нуля раздувает
        // источник в середине кадра на весь кадр сплошным диском.
        float scale = 1.0 - flare.spacing * float(i);
        vec2 at = fract(uv + toCenter * float(i));
        result += chromatic(at, direction, flare.chromaticShift) * edgeWeight(at) * min(scale * scale, 1.0);
    }
    // Ореол - кольцо радиуса haloWidth (круглое и на широком кадре).
    vec2 squared = toCenter * vec2(flare.aspect, 1.0);
    vec2 halo = (length(squared) > 1e-6 ? normalize(squared) : vec2(0.0)) * flare.haloWidth / vec2(flare.aspect, 1.0);
    vec2 haloAt = fract(uv + halo);
    float ring = length(vec2(0.5) - haloAt) / kCornerDistance;
    result += chromatic(haloAt, direction, flare.chromaticShift * kHaloChromaticShare)
              * pow(max(1.0 - ring, 0.0), kEdgeFalloff * 0.5) * flare.haloIntensity;
    fragColor = vec4(result * flare.intensity, 1.0);
}
