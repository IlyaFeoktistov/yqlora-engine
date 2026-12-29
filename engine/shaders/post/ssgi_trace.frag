#version 450

// Экранное GI, шаг 1: из точки кадра несколько лучей по полусфере над её
// нормалью (с весом косинуса) идут шагами по глубине кадра. Попавший луч
// берёт свет прошлого кадра в точке попадания (перенесённой в прошлый кадр
// по камере), без экспозиции; если в прошлом кадре там было другое (по
// расстоянию до камеры), луч считается промахом. Выход: rgb - сумма света попавших лучей,
// делённая на число лучей, a - доля попавших. Шум лучей свой в каждом
// кадре, его убирает ssgi_denoise.frag.
layout(set = 2, binding = 0) uniform sampler2D sceneDepth;
layout(set = 2, binding = 1) uniform sampler2D previousColor;
layout(set = 2, binding = 2) uniform sampler2D drawnExposure;
layout(set = 2, binding = 3) uniform sampler2D previousDistance;

#include "ssgi.glsl"

layout(location = 0) out vec4 fragColor;

const int kRays = 4;
const int kSteps = 12;
const float kGoldenRatio = 0.618034;
const float kNoiseShift = 5.588238;
// Луч за поверхностью глубже этой доли пути до неё - прошёл за предметом,
// а не попал в него.
const float kThickness = 0.15;
// Шаги ближе к точке гуще: доля пути - квадрат доли шага.
const float kStepDistribution = 2.0;
// Второе число лучей - по последовательности R2 (Roberts): с золотым
// сечением точки лучей ложатся ровно.
const float kPlasticRatio = 0.7548777;
const float kTwoPi = 6.28318531;
const vec2 kStepNoiseShift = vec2(17.0, 31.0);
const float kMinExposure = 1e-8;
// Сдвиг начала луча от поверхности: доля расстояния до камеры (точность
// глубины падает с ним).
const float kStartOffset = 1e-3;
// Попадание ещё засчитывается, если луч за поверхностью не глубже этого,
// метры, даже у самого начала.
const float kMinThickness = 0.05;

float gradientNoise(vec2 pixel)
{
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
}

vec3 worldAt(ivec2 pixel)
{
    vec2 uv = (vec2(pixel) + 0.5) / ssgi.depthSize;

    return ssgiWorld(uv, texelFetch(sceneDepth, clamp(pixel, ivec2(0), ivec2(ssgi.depthSize) - 1), 0).r);
}

// Нормаль по глубине: с каждой оси - ближайший по глубине сосед.
vec3 normalAt(ivec2 pixel, vec3 center)
{
    vec3 left = worldAt(pixel - ivec2(1, 0));
    vec3 right = worldAt(pixel + ivec2(1, 0));
    vec3 down = worldAt(pixel - ivec2(0, 1));
    vec3 up = worldAt(pixel + ivec2(0, 1));
    float dCenter = length(center - ssgi.cameraPosition);
    vec3 alongX = abs(length(right - ssgi.cameraPosition) - dCenter) < abs(dCenter - length(left - ssgi.cameraPosition))
                      ? right - center
                      : center - left;
    vec3 alongY = abs(length(up - ssgi.cameraPosition) - dCenter) < abs(dCenter - length(down - ssgi.cameraPosition))
                      ? up - center
                      : center - down;
    vec3 normal = normalize(cross(alongX, alongY));

    return dot(normal, ssgi.cameraPosition - center) < 0.0 ? -normal : normal;
}

// Направление с весом косинуса вокруг normal по двум числам 0..1.
vec3 cosineDirection(vec3 normal, vec2 random)
{
    float angle = kTwoPi * random.x;
    float radius = sqrt(random.y);
    vec3 tangent = normalize(abs(normal.y) < 0.99 ? cross(normal, vec3(0.0, 1.0, 0.0)) : cross(normal, vec3(1.0, 0.0, 0.0)));
    vec3 bitangent = cross(normal, tangent);

    return normalize(tangent * cos(angle) * radius + bitangent * sin(angle) * radius + normal * sqrt(1.0 - random.y));
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy) * ssgi.scale;
    float depth = texelFetch(sceneDepth, pixel, 0).r;
    if (ssgiSky(depth)) {
        fragColor = vec4(0.0);
        return;
    }
    vec3 origin = worldAt(pixel);
    vec3 normal = normalAt(pixel, origin);
    float exposure = max(texelFetch(drawnExposure, ivec2(0), 0).r, kMinExposure);
    vec2 noisePixel = vec2(pixel) + kNoiseShift * float(ssgi.frame % 64);
    float noise = gradientNoise(noisePixel);
    float stepNoise = gradientNoise(noisePixel.yx + kStepNoiseShift);
    // Сдвиг от поверхности: луч не попадает в неё саму.
    vec3 start = origin + normal * kStartOffset * length(origin - ssgi.cameraPosition);

    vec3 light = vec3(0.0);
    float hits = 0.0;
    for (int ray = 0; ray < kRays; ++ray) {
        vec2 random = fract(vec2(noise, stepNoise) + vec2(float(ray) * kGoldenRatio, float(ray) * kPlasticRatio));
        vec3 direction = cosineDirection(normal, random);
        for (int step = 1; step <= kSteps; ++step) {
            float share = pow((float(step) - 1.0 + stepNoise) / float(kSteps), kStepDistribution);
            vec3 point = start + direction * ssgi.radius * max(share, 1.0 / float(kSteps * kSteps));
            vec4 clip = ssgi.viewProjection * vec4(point, 1.0);
            if (clip.w <= 0.0) {
                break;
            }
            vec2 uv = clip.xy / clip.w * 0.5 + 0.5;
            if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) {
                break;
            }
            ivec2 at = ivec2(uv * ssgi.depthSize);
            float sceneDepthHere = texelFetch(sceneDepth, at, 0).r;
            if (ssgiSky(sceneDepthHere)) {
                continue;
            }
            vec3 surface = ssgiWorld(uv, sceneDepthHere);
            float rayDistance = length(point - ssgi.cameraPosition);
            float surfaceDistance = length(surface - ssgi.cameraPosition);
            if (rayDistance > surfaceDistance && rayDistance - surfaceDistance < kThickness * length(point - start) + kMinThickness) {
                vec4 previous = ssgi.previousViewProjection * vec4(surface, 1.0);
                vec2 previousUv = previous.xy / previous.w * 0.5 + 0.5;
                if (previous.w > 0.0 && all(greaterThanEqual(previousUv, vec2(0.0))) && all(lessThanEqual(previousUv, vec2(1.0)))
                    && ssgiSeenBefore(previousDistance, surface, previousUv)) {
                    light += texture(previousColor, previousUv).rgb / exposure;
                    hits += 1.0;
                }
                break;
            }
        }
    }
    fragColor = vec4(light / float(kRays) * ssgi.intensity, hits / float(kRays));
}
