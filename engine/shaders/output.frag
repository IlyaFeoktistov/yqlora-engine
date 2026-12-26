#version 450

#include <yqlora/output.glsl>

// HDR-цель кадра того же размера, что итоговая: пиксель в пиксель.
layout(set = 2, binding = 0) uniform sampler2D hdrColor;
// Свечение (BloomPass), меньшего размера: читается между текселями. Без
// свечения здесь сам кадр и сила 0.
layout(set = 2, binding = 1) uniform sampler2D bloomColor;
// Свет объектива (LensPass): блики и шахты, складываются с кадром. Без них
// - чёрная текстура.
layout(set = 2, binding = 3) uniform sampler2D flareColor;
layout(set = 2, binding = 4) uniform sampler2D shaftsColor;
// Грязь на объективе: множитель всего света, что прошёл через объектив.
layout(set = 2, binding = 5) uniform sampler2D lensDirt;
layout(set = 2, binding = 6) uniform sampler2D starburst;
// Цветокоррекция (GradingLutTexture): цвет после тональной компрессии в sRGB
// - цвет после цветокоррекции. Без неё - таблица, которая цвета не меняет.
layout(set = 2, binding = 7) uniform sampler3D gradingLut;

// Повторяет OutputUniforms в OutputPass.cpp.
layout(set = 2, binding = 2, std140) uniform Output {
    // Линейный цвет свечения.
    vec3 bloomTint;
    float bloomIntensity;
    // 1 - свечение с порогом прибавляется к кадру; 0 - физическое: доля
    // энергии пикселя заменяется разошедшейся, энергия кадра та же.
    int bloomAdditive;
    float dirtIntensity;
    // Поворот лучей бликов (с поворотом камеры): косинус и синус.
    vec2 starburstRotation;
    float aspect;
} outputSettings;

layout(location = 0) out vec4 fragColor;

void main()
{
    vec2 uv = gl_FragCoord.xy / vec2(textureSize(hdrColor, 0));
    vec4 color = texelFetch(hdrColor, ivec2(gl_FragCoord.xy), 0);
    vec3 bloom = texture(bloomColor, uv).rgb * outputSettings.bloomTint;
    if (outputSettings.bloomAdditive != 0) {
        color.rgb += bloom * outputSettings.bloomIntensity;
    } else {
        color.rgb = mix(color.rgb, bloom, outputSettings.bloomIntensity);
    }
    // Лучи - по середине кадра, круглые и на широком, вертятся с камерой.
    vec2 centered = (uv - 0.5) * vec2(outputSettings.aspect, 1.0);
    vec2 rotation = outputSettings.starburstRotation;
    vec2 turned = vec2(rotation.x * centered.x - rotation.y * centered.y, rotation.y * centered.x + rotation.x * centered.y);
    vec3 flare = texture(flareColor, uv).rgb * (1.0 + texture(starburst, turned + 0.5).rgb);
    vec3 lens = flare + texture(shaftsColor, uv).rgb;
    color.rgb += lens;
    color.rgb += (bloom * outputSettings.bloomIntensity + lens) * texture(lensDirt, uv).rgb * outputSettings.dirtIntensity;
    // Кадр непрозрачен; альфу HDR-цели занимают данные проходов (TAA пишет
    // туда экспозицию).
    vec4 encoded = encodeOutput(vec4(color.rgb, 1.0));
    // Узлы таблицы - на краях её текселей, а не в их серединах.
    float cells = float(textureSize(gradingLut, 0).x);
    encoded.rgb = texture(gradingLut, encoded.rgb * ((cells - 1.0) / cells) + 0.5 / cells).rgb;
    fragColor = encoded;
}
