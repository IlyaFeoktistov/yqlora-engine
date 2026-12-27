// Общее у проходов объёмного тумана (fog_inject.frag, fog_integrate.frag):
// блок настроек и ячейки сетки (fog_grid.glsl) в мире.
#include <yqlora/fog_grid.glsl>
#include <yqlora/uniforms.glsl>

// Повторяет FogUniforms в VolumetricFogPass.cpp.
layout(set = 2, binding = 1, std140) uniform Fog {
    // Из NDC в мир и из мира в NDC прошлого кадра, без дрожания TAA.
    mat4 inverseViewProjection;
    mat4 previousViewProjection;
    // Куда смотрит камера, единичный: по нему глубина вида.
    vec3 cameraForward;
    float density;
    // Линейный.
    vec3 albedo;
    float anisotropy;
    vec2 gridSize;
    float baseHeight;
    float heightFalloff;
    float distance;
    float skyLight;
    // Где в срезе берётся ячейка этого кадра (0..1): по кругу дрожания TAA.
    float jitter;
    // Доля прошлого кадра в ячейке; 0 - прошлого нет.
    float historyWeight;
    int slices;
    // Срез, который рисует этот проход.
    int slice;
} fog;

// Направление луча через середину ячейки (пиксель сетки pixel).
vec3 fogRay(vec2 pixel)
{
    vec2 ndc = pixel / fog.gridSize * 2.0 - 1.0;
    vec4 far = fog.inverseViewProjection * vec4(ndc, 1.0, 1.0);

    return normalize(far.xyz / far.w - view.cameraPosition);
}

// Защита от деления на ноль у луча поперёк камеры.
const float kMinRayCosine = 1e-4;

// Длина луча ray на метр глубины вида.
float fogRayScale(vec3 ray)
{
    return 1.0 / max(dot(ray, fog.cameraForward), kMinRayCosine);
}
