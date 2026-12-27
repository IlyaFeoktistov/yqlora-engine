// Тень облаков на земле (CloudsPass): карта доли света солнца, прошедшего
// слой облаков, над квадратом земли вокруг камеры (frame.cloudShadow).
#ifndef YQLORA_CLOUD_SHADOW_GLSL
#define YQLORA_CLOUD_SHADOW_GLSL

#include <yqlora/uniforms.glsl>

layout(set = 0, binding = 8) uniform sampler2D cloudShadowMap;

// Ниже этой высоты солнца карта не берётся: точка земли под лучом уходит
// за край квадрата.
const float YQLORA_CLOUD_SHADOW_MIN_SUN = 0.05;

// Доля света солнца в точке position (мир): идёт по лучу к солнцу до земли
// и берёт карту там. Без карты и вне квадрата - 1.
float cloudShadow(vec3 position)
{
    if (frame.cloudShadow.w == 0.0 || frame.hasSun == 0) {
        return 1.0;
    }
    vec3 toSun = -frame.sunDirection;
    vec2 ground = position.xz - toSun.xz * (position.y / max(toSun.y, YQLORA_CLOUD_SHADOW_MIN_SUN));
    vec2 uv = (ground - frame.cloudShadow.xy) / frame.cloudShadow.z + 0.5;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) {
        return 1.0;
    }

    return texture(cloudShadowMap, uv).r;
}

#endif
