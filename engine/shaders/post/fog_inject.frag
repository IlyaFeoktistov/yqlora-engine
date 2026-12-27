#version 450

// Объёмный туман, шаг 1: в каждой ячейке среза fog.slice - плотность
// воздуха и свет, который он рассеивает к камере: солнце сквозь атмосферу и
// каскады теней, остальные направленные источники, свет неба; функция фазы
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

float fogDensity(vec3 position)
{
    return fog.density * min(1.0, exp(-fog.heightFalloff * (position.y - fog.baseHeight)));
}

void main()
{
    vec3 ray = fogRay(gl_FragCoord.xy);
    float depth = fogSliceDepth(float(fog.slice) + fog.jitter, fog.distance, float(fog.slices));
    vec3 position = view.cameraPosition + ray * depth * fogRayScale(ray);
    float density = fogDensity(position);

    vec3 light = texelFetch(ambientHarmonics, ivec2(0, 0), 0).rgb * kHarmonicsZeroBasis * frame.ambientIntensity
                 * fog.skyLight;
    for (int i = 0; i < frame.directionalCount; ++i) {
        DirectionalLight directional = frame.directionalLights[i];
        vec3 illuminance = directional.color;
        if (i == 0 && frame.hasSun != 0) {
            illuminance *= atmosphereTransmittance(position, -directional.direction) * sunShadowInAir(position);
        }
        light += illuminance * henyeyGreenstein(dot(directional.direction, -ray), fog.anisotropy);
    }
    vec4 current = vec4(density * fog.albedo * light, density);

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
