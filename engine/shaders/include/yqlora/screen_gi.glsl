// Экранное GI вида (ScreenGiPass): в каждом пикселе rgb - свет попавших
// лучей, делённый на число лучей, a - доля попавших; рядом - расстояние до
// камеры поверхности, для которой он посчитан. shade() складывает свет
// попавших лучей со светом сетки проб (или неба) для промахнувшихся.
#ifndef YQLORA_SCREEN_GI_GLSL
#define YQLORA_SCREEN_GI_GLSL

#include <yqlora/occlusion.glsl>
#include <yqlora/uniforms.glsl>

layout(set = 1, binding = 16) uniform sampler2D viewScreenGi;
layout(set = 1, binding = 17) uniform sampler2D viewSurfaceDistance;

// Рассеянный свет в точке position: irradiance (свет сетки или неба) с
// поправкой экранного GI, если оно посчитано для этой поверхности.
vec3 withScreenGi(vec3 irradiance, vec3 position)
{
#ifdef YQLORA_FRAGMENT
    ivec2 last = textureSize(viewScreenGi, 0) - 1;
    ivec2 pixel = min(ivec2(gl_FragCoord.xy), last);
    float surface = texelFetch(viewSurfaceDistance, min(pixel, textureSize(viewSurfaceDistance, 0) - 1), 0).r;
    float distanceToCamera = length(position - view.cameraPosition);
    if (surface > 0.0 && abs(surface - distanceToCamera) <= YQLORA_OCCLUSION_DISTANCE_TOLERANCE * distanceToCamera) {
        vec4 screen = texelFetch(viewScreenGi, pixel, 0);
        return screen.rgb + (1.0 - screen.a) * irradiance;
    }
#endif

    return irradiance;
}

#endif
