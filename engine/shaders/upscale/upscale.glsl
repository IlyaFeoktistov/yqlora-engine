// Общее у проходов FSR 1: исходный кадр, блок размеров и резкости,
// настройка ffx_a.h на GLSL. Кадр в sRGB-кодировке, как ждёт FSR.
#ifndef YQLORA_UPSCALE_GLSL
#define YQLORA_UPSCALE_GLSL

#define A_GPU 1
#define A_GLSL 1
#include <ffx/ffx_a.h>

layout(set = 2, binding = 0) uniform sampler2D source;

// Повторяет UpscaleUniforms в UpscalePass.cpp.
layout(set = 2, binding = 1, std140) uniform Upscale {
    // Размер исходного кадра и цели в пикселях.
    vec2 inputSize;
    vec2 outputSize;
    // Ступени ослабления резкости RCAS: 0 - самая резкая.
    float sharpnessStops;
} upscale;

layout(location = 0) out vec4 fragColor;

#endif
