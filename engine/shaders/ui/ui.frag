#version 450

#include <yqlora/color.glsl>

layout(set = 2, binding = 0, std140) uniform Ui {
    vec2 screenSize;
    // 1 - текстура в sRGB, её чтение уже в линейном цвете.
    float encodeTexture;
    // Больше нуля - глифы из атласа полей расстояний такой ширины (пиксели
    // атласа), координаты текстуры - в его пикселях.
    float distanceRange;
} ui;

layout(set = 2, binding = 1) uniform sampler2D uiTexture;

layout(location = 0) in vec2 vUv;
layout(location = 1) in vec4 vColor;

layout(location = 0) out vec4 fragColor;

float median(vec3 value)
{
    return max(min(value.r, value.g), min(max(value.r, value.g), value.b));
}

// Покрытие пикселя глифом по многоканальному полю (Chlumsky): ширина поля
// переводится в пиксели экрана, край сглажен ровно на пиксель при любом
// размере текста.
float glyphCoverage()
{
    vec2 atlasSize = vec2(textureSize(uiTexture, 0));
    vec2 uv = vUv / atlasSize;
    float distance = median(texture(uiTexture, uv).rgb);
    vec2 unitRange = vec2(ui.distanceRange) / atlasSize;
    vec2 screenTexelSize = vec2(1.0) / fwidth(uv);
    float screenRange = max(0.5 * dot(unitRange, screenTexelSize), 1.0);

    return clamp(screenRange * (distance - 0.5) + 0.5, 0.0, 1.0);
}

// Итоговая цель хранит sRGB, и интерфейс смешивается в нём: цвета
// элементов - как их выбрал человек.
void main()
{
    if (ui.distanceRange > 0.0) {
        fragColor = vec4(vColor.rgb, vColor.a * glyphCoverage());

        return;
    }
    vec4 texel = texture(uiTexture, vUv);
    if (ui.encodeTexture > 0.5) {
        texel.rgb = linearToSrgb(texel.rgb);
    }
    fragColor = texel * vColor;
}
