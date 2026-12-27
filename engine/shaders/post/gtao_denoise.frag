#version 450

// Затенение окружением, шаг 2: шум GTAO размывается по соседям 5 x 5 той
// же поверхности (соседи на другом расстоянии от камеры не берутся), сырое
// затенение половинного разрешения заодно поднимается до кадра. Степень
// intensity - здесь, в конце.
layout(set = 2, binding = 0) uniform sampler2D sceneDepth;
layout(set = 2, binding = 1) uniform sampler2D rawOcclusion;

#include "gtao.glsl"

layout(location = 0) out vec4 fragColor;

const int kKernelRadius = 2;
// Ширина гауссова веса соседей, тексели сырого затенения.
const float kSpatialSigma = 1.5;
// Меньше этого суммарного веса - своих соседей нет (тонкое в половинном
// разрешении), и пиксель остаётся без затенения.
const float kMinWeight = 1e-3;
// Сосед - та же поверхность, если его расстояние до камеры отличается не
// больше этой доли: шире, чем у самого текселя, ведь соседи - другие точки.
const float kSameSurface = 0.05;

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    float depth = texelFetch(sceneDepth, pixel, 0).r;
    if (isSky(depth)) {
        fragColor = YQLORA_NO_OCCLUSION;
        return;
    }
    float distanceToCamera = length(viewPosition(pixel, depth));
    ivec2 last = textureSize(rawOcclusion, 0) - 1;
    // Где пиксель кадра лежит в сыром затенении, в его текселях.
    vec2 center = (vec2(pixel) + 0.5) / float(gtao.scale) - 0.5;
    ivec2 nearest = ivec2(floor(center + 0.5));

    float weights = 0.0;
    float visibility = 0.0;
    vec3 bentNormal = vec3(0.0);
    for (int y = -kKernelRadius; y <= kKernelRadius; ++y) {
        for (int x = -kKernelRadius; x <= kKernelRadius; ++x) {
            ivec2 at = clamp(nearest + ivec2(x, y), ivec2(0), last);
            vec4 texel = texelFetch(rawOcclusion, at, 0);
            if (texel.a <= 0.0 || abs(texel.a - distanceToCamera) > kSameSurface * distanceToCamera) {
                continue;
            }
            vec2 offset = vec2(at) - center;
            float weight = exp(-dot(offset, offset) / (2.0 * kSpatialSigma * kSpatialSigma));
            weights += weight;
            visibility += texel.r * weight;
            bentNormal += octahedralDecode(texel.gb) * weight;
        }
    }
    if (weights < kMinWeight || dot(bentNormal, bentNormal) <= 0.0) {
        fragColor = YQLORA_NO_OCCLUSION;
        return;
    }
    visibility = pow(visibility / weights, gtao.intensity);
    fragColor = packOcclusion(visibility, normalize(bentNormal), distanceToCamera);
}
