#version 450

#include <yqlora/color.glsl>

layout(set = 2, binding = 0, std140) uniform Ui {
    vec2 screenSize;
    float encodeTexture;
} ui;

layout(set = 2, binding = 1) uniform sampler2D uiTexture;

layout(location = 0) in vec2 vUv;
layout(location = 1) in vec4 vColor;

layout(location = 0) out vec4 fragColor;

// Итоговая цель хранит sRGB, и интерфейс смешивается в нём: цвета
// элементов - как их выбрал человек.
void main()
{
    vec4 texel = texture(uiTexture, vUv);
    if (ui.encodeTexture > 0.5) {
        texel.rgb = linearToSrgb(texel.rgb);
    }
    fragColor = texel * vColor;
}
