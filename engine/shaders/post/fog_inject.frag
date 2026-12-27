#version 450

// Объёмный туман, шаг 1: в каждой ячейке среза fogSlice.slice - плотность
// воздуха (туман камеры и объёмы тумана с клубами) и свет, который он
// рассеивает к камере: солнце сквозь атмосферу и каскады теней, остальные
// направленные источники, точечные и прожекторы сквозь атлас теней (каждый
// со своим множителем volumetric), свет неба; функция фазы
// Хеньи-Гринстейна. Выход: rgb - рассеянный свет на метр пути (ниты на
// метр), a - ослабление на метр. Место в срезе дрожит по кругу TAA, а прошлый
// кадр, перенесённый в эту ячейку, смешивается с ним: полос нет.
layout(set = 2, binding = 0) uniform sampler3D history;

#include <yqlora/lighting.glsl>

#include "fog.glsl"

layout(location = 0) out vec4 fragColor;

const float kFourPi = 12.5663706;
// Свет неба поровну со всех сторон: нулевая гармоника, умноженная на её
// базисную функцию, - средняя яркость по сфере.
const float kHarmonicsZeroBasis = 0.282095;

// Доля света, рассеянного на угол с косинусом cosAngle, на стерадиан.
float henyeyGreenstein(float cosAngle, float g)
{
    float denominator = 1.0 + g * g - 2.0 * g * cosAngle;

    return (1.0 - g * g) / (kFourPi * denominator * sqrt(denominator));
}

// Шум значений (Quilez): гладкий, 0..1, без текстуры.
float fogHash(vec3 point)
{
    point = fract(point * 0.3183099 + 0.1) * 17.0;

    return fract(point.x * point.y * point.z * (point.x + point.y + point.z));
}

float valueNoise(vec3 point)
{
    vec3 cell = floor(point);
    vec3 f = fract(point);
    f = f * f * (3.0 - 2.0 * f);
    float x00 = mix(fogHash(cell), fogHash(cell + vec3(1, 0, 0)), f.x);
    float x10 = mix(fogHash(cell + vec3(0, 1, 0)), fogHash(cell + vec3(1, 1, 0)), f.x);
    float x01 = mix(fogHash(cell + vec3(0, 0, 1)), fogHash(cell + vec3(1, 0, 1)), f.x);
    float x11 = mix(fogHash(cell + vec3(0, 1, 1)), fogHash(cell + vec3(1, 1, 1)), f.x);

    return mix(mix(x00, x10, f.y), mix(x01, x11, f.y), f.z);
}

// Вторая октава клубов: мельче (не ровно вдвое, чтобы решётки октав не
// совпадали) и слабее.
const float kSecondOctaveScale = 2.03;
const float kSecondOctaveShare = 0.34;

// Клубы: две октавы шума.
float fogBillows(vec3 point)
{
    return mix(valueNoise(point), valueNoise(point * kSecondOctaveScale), kSecondOctaveShare);
}

// Доля объёма volume в точке position: 1 внутри формы, по краю
// blendDistance (метры) до 0, как zoneWeight.
float fogVolumeWeight(FogVolume volume, vec3 position)
{
    if (volume.type == kFogShapeGlobal) {
        return 1.0;
    }
    vec3 local = (volume.worldToLocal * vec4(position, 1.0)).xyz;
    vec3 closest = local;
    if (volume.type == kFogShapeBox) {
        closest = clamp(local, -volume.halfSize, volume.halfSize);
    } else if (length(local) > volume.radius) {
        closest = local * (volume.radius / length(local));
    }
    if (closest == local) {
        return 1.0;
    }
    if (volume.blendDistance <= 0.0) {
        return 0.0;
    }
    float outside = length(position - (volume.localToWorld * vec4(closest, 1.0)).xyz);

    return clamp(1.0 - outside / volume.blendDistance, 0.0, 1.0);
}

// Плотность тумана в точке (ослабление на метр) и его линейное альбедо:
// туман камеры, редеющий с высотой, и объёмы тумана с клубами.
vec4 fogMedium(vec3 position)
{
    float density = fog.density * min(1.0, exp(-fog.heightFalloff * (position.y - fog.baseHeight)));
    vec3 scattering = density * fog.albedo;
    for (int i = 0; i < fog.volumeCount; ++i) {
        FogVolume volume = fog.volumes[i];
        float weight = fogVolumeWeight(volume, position);
        if (weight <= 0.0) {
            continue;
        }
        float billows = fogBillows((position - volume.noiseOffset) / volume.noiseScale);
        float added = volume.density * weight * max(0.0, 1.0 + volume.noiseStrength * (2.0 * billows - 1.0));
        density += added;
        scattering += added * volume.albedo;
    }

    return vec4(density > 0.0 ? scattering / density : fog.albedo, density);
}

void main()
{
    vec3 ray = fogRay(gl_FragCoord.xy);
    float depth = fogSliceDepth(float(fogSlice.slice) + fog.jitter, fog.distance, float(fog.slices));
    vec3 position = view.cameraPosition + ray * depth * fogRayScale(ray);
    vec4 medium = fogMedium(position);

    vec3 light = texelFetch(ambientHarmonics, ivec2(0, 0), 0).rgb * kHarmonicsZeroBasis * frame.ambientIntensity
                 * fog.skyLight;
    for (int i = 0; i < frame.directionalCount; ++i) {
        DirectionalLight directional = frame.directionalLights[i];
        vec3 illuminance = directional.color * directional.volumetric;
        if (i == 0 && frame.hasSun != 0) {
            illuminance *= atmosphereTransmittance(position, -directional.direction) * sunShadowInAir(position)
                           * cloudShadow(position);
        }
        light += illuminance * henyeyGreenstein(dot(directional.direction, -ray), fog.anisotropy);
    }
    for (int i = 0; i < frame.punctualCount; ++i) {
        PunctualLight punctual = frame.punctualLights[i];
        vec3 offset = punctual.position - position;
        float distanceSquared = max(dot(offset, offset), YQLORA_MIN_DISTANCE_SQUARED);
        vec3 toLight = offset * inversesqrt(distanceSquared);
        float cone = clamp(dot(punctual.direction, -toLight) * punctual.angleScale + punctual.angleOffset, 0.0, 1.0);
        float attenuation = rangeWindow(sqrt(distanceSquared), punctual.range) * cone * cone / distanceSquared
                            * punctual.volumetric;
        if (attenuation > 0.0) {
            attenuation *= punctualShadowInAir(i, position, punctual.position);
            light += punctual.color * attenuation * henyeyGreenstein(dot(-toLight, -ray), fog.anisotropy);
        }
    }
    vec4 current = vec4(medium.a * medium.rgb * light, medium.a);

    if (fog.historyWeight > 0.0) {
        vec4 previous = fog.previousViewProjection * vec4(position, 1.0);
        if (previous.w > 0.0) {
            vec3 coord = vec3(
                previous.xy / previous.w * 0.5 + 0.5,
                fogSliceOf(previous.w, fog.distance, float(fog.slices)) / float(fog.slices)
            );
            if (all(greaterThanEqual(coord, vec3(0.0))) && all(lessThanEqual(coord, vec3(1.0)))) {
                current = mix(current, texture(history, coord), fog.historyWeight);
            }
        }
    }
    fragColor = current;
}
