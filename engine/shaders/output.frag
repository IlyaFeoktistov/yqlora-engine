#version 450

#include <yqlora/output.glsl>

// HDR-цель кадра того же размера, что итоговая: пиксель в пиксель.
layout(set = 2, binding = 0) uniform sampler2D hdrColor;
// Свечение (BloomPass), меньшего размера: читается между текселями. Без
// свечения здесь сам кадр и сила 0.
layout(set = 2, binding = 1) uniform sampler2D bloomColor;

// Повторяет OutputUniforms в OutputPass.cpp.
layout(set = 2, binding = 2, std140) uniform Output {
    // Линейный цвет свечения.
    vec3 bloomTint;
    float bloomIntensity;
    // 1 - свечение с порогом прибавляется к кадру; 0 - физическое: доля
    // энергии пикселя заменяется разошедшейся, энергия кадра та же.
    int bloomAdditive;
} outputSettings;

layout(location = 0) out vec4 fragColor;

void main()
{
    vec4 color = texelFetch(hdrColor, ivec2(gl_FragCoord.xy), 0);
    vec3 bloom = texture(bloomColor, gl_FragCoord.xy / vec2(textureSize(hdrColor, 0))).rgb * outputSettings.bloomTint;
    if (outputSettings.bloomAdditive != 0) {
        color.rgb += bloom * outputSettings.bloomIntensity;
    } else {
        color.rgb = mix(color.rgb, bloom, outputSettings.bloomIntensity);
    }
    // Кадр непрозрачен; альфу HDR-цели занимают данные проходов (TAA пишет
    // туда экспозицию).
    fragColor = encodeOutput(vec4(color.rgb, 1.0));
}
