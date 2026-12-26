#version 450

// Глубина резкости, шаг 3: резкий кадр и размытый (вдвое меньше)
// смешиваются по кружку нерезкости пикселя или размытого переднего плана,
// который на него заходит.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D sharp;
layout(set = 2, binding = 1) uniform sampler2D sceneDepth;
layout(set = 2, binding = 2) uniform sampler2D blurred;

#include "dof.glsl"

layout(location = 0) out vec4 fragColor;

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec4 color = texelFetch(sharp, pixel, 0);
    vec4 blur = texture(blurred, vUv);
    float coc = abs(circleOfConfusion(viewDistance(vUv, texelFetch(sceneDepth, pixel, 0).r)));
    // Кружок размытого - в пикселях половинного размера.
    float near = max(-blur.a, 0.0) * 2.0;
    float amount = smoothstep(0.5, 1.5, max(coc, near));
    fragColor = vec4(mix(color.rgb, blur.rgb, amount), color.a);
}
