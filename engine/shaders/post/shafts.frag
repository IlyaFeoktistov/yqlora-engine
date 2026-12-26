#version 450

// Световые шахты (Kenny Mitchell, "Volumetric Light Scattering as a
// Post-Process", GPU Gems 3, 2007): от пикселя к солнцу на экране
// собирается свет неба там, где глубина - дальняя плоскость, с затуханием
// по шагам. Предмет на пути к солнцу перекрывает небо - за ним тёмная
// полоса.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D hdrColor;
layout(set = 2, binding = 1) uniform sampler2D sceneDepth;

// Повторяет ShaftsUniforms в LensPass.cpp.
layout(set = 2, binding = 2, std140) uniform Shafts {
    // Линейный.
    vec3 tint;
    float intensity;
    // Солнце на экране (как uv).
    vec2 sun;
    float reach;
    float decay;
    // 0..1: шахты гаснут, когда солнце уходит за край кадра.
    float visibility;
    int samples;
} shafts;

layout(location = 0) out vec4 fragColor;

// Глубина неба: всё, что дальше этого, - небо.
const float kSkyDepth = 0.99999;

vec3 sky(vec2 uv)
{
    return texture(sceneDepth, uv).r >= kSkyDepth ? texture(hdrColor, uv).rgb : vec3(0.0);
}

void main()
{
    vec2 step = (vUv - shafts.sun) * shafts.reach / float(shafts.samples);
    vec2 uv = vUv;
    float weight = 1.0;
    vec3 sum = vec3(0.0);
    for (int i = 0; i < shafts.samples; ++i) {
        uv -= step;
        sum += sky(uv) * weight;
        weight *= shafts.decay;
    }
    fragColor = vec4(sum / float(shafts.samples) * shafts.intensity * shafts.tint * shafts.visibility, 1.0);
}
