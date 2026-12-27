// Перевод цвета между линейным RGB и sRGB.
#ifndef YQLORA_COLOR_GLSL
#define YQLORA_COLOR_GLSL

// Точная кривая sRGB (IEC 61966-2-1), как math::srgbToLinear в C++.
const float YQLORA_SRGB_LINEAR_SLOPE = 12.92;
const float YQLORA_SRGB_OFFSET = 0.055;
const float YQLORA_SRGB_GAMMA = 2.4;

vec3 linearToSrgb(vec3 color)
{
    const float kLinearSegmentEnd = 0.0031308;
    color = clamp(color, 0.0, 1.0);
    vec3 curve = (1.0 + YQLORA_SRGB_OFFSET) * pow(color, vec3(1.0 / YQLORA_SRGB_GAMMA)) - YQLORA_SRGB_OFFSET;

    return mix(color * YQLORA_SRGB_LINEAR_SLOPE, curve, step(kLinearSegmentEnd, color));
}

vec3 srgbToLinear(vec3 color)
{
    const float kEncodedSegmentEnd = 0.04045;
    vec3 curve = pow((color + YQLORA_SRGB_OFFSET) / (1.0 + YQLORA_SRGB_OFFSET), vec3(YQLORA_SRGB_GAMMA));

    return mix(color / YQLORA_SRGB_LINEAR_SLOPE, curve, step(kEncodedSegmentEnd, color));
}

#endif
