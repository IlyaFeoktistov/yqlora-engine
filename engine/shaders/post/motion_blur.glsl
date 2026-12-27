// Общее для проходов размытия в движении (MotionBlurPass): смаз пикселя за
// время открытого затвора, в пикселях.
#ifndef YQLORA_MOTION_BLUR_GLSL
#define YQLORA_MOTION_BLUR_GLSL

// Повторяет MotionBlurUniforms в MotionBlurPass.cpp.
layout(set = 2, binding = 4, std140) uniform MotionBlur {
    // Из точки этого кадра (NDC и глубина) в прошлый: сдвиг от камеры.
    mat4 reprojection;
    // Из NDC и глубины в пространство камеры.
    mat4 inverseProjection;
    // Доля кадра, пока затвор открыт (угол / 360).
    float shutter;
    float cameraShare;
    float objectShare;
    // Предел длины смаза, пиксели.
    float maxLength;
    int samples;
    // Сторона плитки в пикселях.
    int tileSize;
} motionBlur;

// DepthPrepass::kNoVelocity: пиксель без вектора.
const float YQLORA_NO_VELOCITY = 64.0;

// Смаз пикселя pixel кадра размера size по его векторам и глубине.
vec2 blurAt(sampler2D velocity, sampler2D depth, ivec2 pixel, vec2 size)
{
    vec2 uv = (vec2(pixel) + 0.5) / size;
    float z = texelFetch(depth, pixel, 0).r;
    vec4 previous = motionBlur.reprojection * vec4(uv * 2.0 - 1.0, z, 1.0);
    vec2 cameraMotion = uv - (previous.xy / previous.w * 0.5 + 0.5);
    vec2 total = texelFetch(velocity, pixel, 0).rg;
    if (total.x >= 0.5 * YQLORA_NO_VELOCITY) {
        total = cameraMotion;
    }
    vec2 blur = (cameraMotion * motionBlur.cameraShare + (total - cameraMotion) * motionBlur.objectShare)
                * motionBlur.shutter * size;
    float len = length(blur);

    return len > motionBlur.maxLength ? blur * (motionBlur.maxLength / len) : blur;
}

#endif
