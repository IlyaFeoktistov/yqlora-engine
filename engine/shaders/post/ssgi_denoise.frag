#version 450

// Экранное GI, шаг 2: трасса (половина разрешения, шумная) размывается по
// соседям 5 x 5 той же поверхности и поднимается до кадра, затем
// смешивается с прошлыми кадрами, перенесёнными по камере и ограниченными
// соседями этого кадра; где в прошлом кадре была другая поверхность,
// прошлого нет.
layout(set = 2, binding = 0) uniform sampler2D sceneDepth;
layout(set = 2, binding = 1) uniform sampler2D traced;
layout(set = 2, binding = 2) uniform sampler2D history;
layout(set = 2, binding = 3) uniform sampler2D previousDistance;

#include "ssgi.glsl"

layout(location = 0) out vec4 fragColor;

const int kKernelRadius = 2;
const float kSpatialSigma = 1.5;
const float kMinWeight = 1e-3;

float distanceAt(ivec2 pixel)
{
    vec2 uv = (vec2(pixel) + 0.5) / ssgi.depthSize;

    return length(ssgiWorld(uv, texelFetch(sceneDepth, pixel, 0).r) - ssgi.cameraPosition);
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    float depth = texelFetch(sceneDepth, pixel, 0).r;
    if (ssgiSky(depth)) {
        fragColor = vec4(0.0);
        return;
    }
    vec3 world = ssgiWorld((vec2(pixel) + 0.5) / ssgi.depthSize, depth);
    float distanceToCamera = length(world - ssgi.cameraPosition);
    ivec2 last = textureSize(traced, 0) - 1;
    ivec2 depthLast = ivec2(ssgi.depthSize) - 1;
    vec2 center = (vec2(pixel) + 0.5) / float(ssgi.scale) - 0.5;
    ivec2 nearest = ivec2(floor(center + 0.5));

    vec4 sum = vec4(0.0);
    float weights = 0.0;
    vec4 lo = vec4(1e30);
    vec4 hi = vec4(-1e30);
    for (int y = -kKernelRadius; y <= kKernelRadius; ++y) {
        for (int x = -kKernelRadius; x <= kKernelRadius; ++x) {
            ivec2 at = clamp(nearest + ivec2(x, y), ivec2(0), last);
            float neighbour = distanceAt(min(at * ssgi.scale, depthLast));
            if (!ssgiSameSurface(neighbour, distanceToCamera)) {
                continue;
            }
            vec4 value = texelFetch(traced, at, 0);
            vec2 offset = vec2(at) - center;
            float weight = exp(-dot(offset, offset) / (2.0 * kSpatialSigma * kSpatialSigma));
            sum += value * weight;
            weights += weight;
            lo = min(lo, value);
            hi = max(hi, value);
        }
    }
    vec4 current = weights > kMinWeight ? sum / weights : vec4(0.0);
    if (ssgi.historyWeight > 0.0 && weights > kMinWeight) {
        vec4 previous = ssgi.previousViewProjection * vec4(world, 1.0);
        vec2 previousUv = previous.xy / previous.w * 0.5 + 0.5;
        if (previous.w > 0.0 && all(greaterThanEqual(previousUv, vec2(0.0))) && all(lessThanEqual(previousUv, vec2(1.0)))
            && ssgiSeenBefore(previousDistance, world, previousUv)) {
            vec4 past = clamp(texture(history, previousUv), lo, hi);
            current = mix(current, past, ssgi.historyWeight);
        }
    }
    fragColor = current;
}
