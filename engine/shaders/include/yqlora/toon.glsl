// Освещение полосами для мультяшного вида (шейдер Toon): свет каждого
// источника вместе с его тенью делится на полосы, свет неба ровный, без
// перепадов по нормали, по краю силуэта - подсветка. Единицы те же, что у
// shade(): результат - яркость в нитах с экспозицией вида.
#ifndef YQLORA_TOON_GLSL
#define YQLORA_TOON_GLSL

#include <yqlora/lighting.glsl>

struct ToonLighting {
    // Уровней яркости от источника, считая неосвещённый.
    int bands;
    // Ширина перехода между полосами, доля полосы: 0 - резкий.
    float softness;
    // Подсветка края: цвет, умноженный на силу (1 - яркость белого под тем
    // же светом), и ширина - доля от края силуэта к середине.
    vec3 rim;
    float rimWidth;
};

// Ступенька от 0 к 1 сразу за edge, плавная на ширине width; при width 0 -
// резкая.
float toonStep(float edge, float width, float x)
{
    return width > 0.0 ? smoothstep(edge, edge + width, x) : float(x > edge);
}

// Освещённость light 0..1 полосами: 0 только там, где света нет совсем,
// поэтому граница тени остаётся на месте.
float toonBand(float light, int bands, float softness)
{
    float steps = float(max(bands, 2) - 1);
    float scaled = clamp(light, 0.0, 1.0) * steps;
    float band = floor(scaled);

    return min(band + toonStep(0.0, softness, scaled - band), steps) / steps;
}

// Свет неба без перепадов по нормали: его среднее по всем направлениям
// (нулевая гармоника), яркость белой рассеивающей поверхности.
vec3 flatAmbientLight()
{
    vec3 average = texelFetch(ambientHarmonics, ivec2(0), 0).rgb * harmonicsCosineBand(0) * harmonicsBasis(0, vec3(0.0));

    return max(average, vec3(0.0)) * frame.ambientIntensity;
}

vec4 shadeToon(Surface surface, ToonLighting toon)
{
#if defined(YQLORA_IMPOSTOR_CAPTURE) && defined(YQLORA_FRAGMENT)
    return impostorCaptureResult(surface);
#elif !defined(YQLORA_SHADES_COLOR)
    return uncoloredResult(surface.alpha);
#else
    discardLodFade();
    applyDecals(surface);
    vec3 toView = normalize(view.cameraPosition - surface.position);
    float visibility = surface.occlusion * screenOcclusion(surface.position, surface.normal).visibility;
    // Яркость белой поверхности под всем светом точки: по ней - подсветка.
    vec3 white = flatAmbientLight() * visibility;
    vec3 color = surface.baseColor * white;
    vec3 diffuse = surface.baseColor / YQLORA_PI;
    for (int i = 0; i < frame.directionalCount; ++i) {
        LightSample light = directionalLightAt(i, surface);
        float lit = toonBand(max(dot(surface.normal, light.toLight), 0.0) * light.shadow, toon.bands, toon.softness);
        color += diffuse * light.illuminance * lit;
        white += light.illuminance * light.shadow / YQLORA_PI;
    }
    for (int i = 0; i < frame.punctualCount; ++i) {
        LightSample light = punctualLightAt(i, surface);
        if (any(greaterThan(light.illuminance, vec3(0.0)))) {
            float lit = toonBand(max(dot(surface.normal, light.toLight), 0.0) * light.shadow, toon.bands, toon.softness);
            color += diffuse * light.illuminance * lit;
            white += light.illuminance * light.shadow / YQLORA_PI;
        }
    }
    float edge = 1.0 - max(dot(surface.normal, toView), 0.0);
    float rim = toon.rimWidth > 0.0 ? toonStep(1.0 - toon.rimWidth, toon.softness * toon.rimWidth, edge) : 0.0;
    color += toon.rim * rim * white;

    return finishShading(color, surface);
#endif
}

#endif
