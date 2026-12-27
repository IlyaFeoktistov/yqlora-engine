// Объёмный туман вида (VolumetricFogPass): в срезе s сетки (fog_grid.glsl)
// rgb - свет, рассеянный туманом по пути от камеры до дальнего края среза
// (ниты, до экспозиции), a - доля света, которая этот путь проходит.
#ifndef YQLORA_FOG_GLSL
#define YQLORA_FOG_GLSL

#include <yqlora/fog_grid.glsl>
#include <yqlora/uniforms.glsl>

layout(set = 1, binding = 14) uniform sampler3D viewFog;

// Туман от камеры до глубины вида depth в точке экрана uv.
vec4 volumetricFogAt(vec2 uv, float depth)
{
    float slices = float(view.fogSlices);
    float slice = min(fogSliceOf(depth, view.fogDistance, slices), slices);
    // Значение среза - до его дальнего края: ближе первого - от чистого
    // воздуха у камеры к первому срезу.
    if (slice < 1.0) {
        return mix(vec4(0.0, 0.0, 0.0, 1.0), texture(viewFog, vec3(uv, 0.5 / slices)), slice);
    }

    return texture(viewFog, vec3(uv, (slice - 0.5) / slices));
}

// Цвет color точки position (мир), увиденный сквозь туман.
vec3 applyVolumetricFog(vec3 color, vec3 position)
{
    if (view.fogSlices == 0) {
        return color;
    }
    vec4 clip = view.unjitteredViewProjection * vec4(position, 1.0);
    vec4 fog = volumetricFogAt(clip.xy / clip.w * 0.5 + 0.5, clip.w);

    return color * fog.a + fog.rgb;
}

// Небо в направлении direction: за всей сеткой тумана.
vec3 applySkyVolumetricFog(vec3 color, vec3 direction)
{
    if (view.fogSlices == 0) {
        return color;
    }
    vec4 clip = view.unjitteredViewProjection * vec4(direction, 0.0);
    vec4 fog = volumetricFogAt(clip.xy / clip.w * 0.5 + 0.5, view.fogDistance);

    return color * fog.a + fog.rgb;
}

#endif
