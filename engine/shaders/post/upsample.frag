#version 450

// Шаг увеличения свечения: меньший уровень растягивается фильтром-шатром
// 3 x 3 и смешивается с уровнем этого размера по доле scatter. Сумма весов
// - 1, поэтому энергия не теряется и не прибавляется: больше scatter - та же
// энергия расходится шире.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D high;
layout(set = 2, binding = 1) uniform sampler2D low;

// Повторяет UpsampleUniforms в BloomPass.cpp.
layout(set = 2, binding = 2, std140) uniform Upsample {
    float scatter;
} upsample;

layout(location = 0) out vec4 fragColor;

vec3 tap(vec2 texel, float x, float y)
{
    return texture(low, vUv + texel * vec2(x, y)).rgb;
}

void main()
{
    vec2 texel = 1.0 / vec2(textureSize(low, 0));
    vec3 tent = tap(texel, 0.0, 0.0) * 4.0;
    tent += (tap(texel, -1.0, 0.0) + tap(texel, 1.0, 0.0) + tap(texel, 0.0, -1.0) + tap(texel, 0.0, 1.0)) * 2.0;
    tent += tap(texel, -1.0, -1.0) + tap(texel, 1.0, -1.0) + tap(texel, -1.0, 1.0) + tap(texel, 1.0, 1.0);
    vec3 color = mix(texture(high, vUv).rgb, tent / 16.0, upsample.scatter);
    fragColor = vec4(color, 1.0);
}
