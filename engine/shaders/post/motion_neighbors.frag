#version 450

// Размытие в движении, шаг 2: самый длинный смаз среди плитки и восьми
// соседних - так смаз предмета заходит и на соседнюю плитку.
layout(set = 2, binding = 0) uniform sampler2D tiles;

layout(location = 0) out vec4 fragColor;

void main()
{
    ivec2 tile = ivec2(gl_FragCoord.xy);
    ivec2 last = textureSize(tiles, 0) - 1;
    vec2 longest = vec2(0.0);
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            vec2 blur = texelFetch(tiles, clamp(tile + ivec2(x, y), ivec2(0), last), 0).rg;
            if (dot(blur, blur) > dot(longest, longest)) {
                longest = blur;
            }
        }
    }
    fragColor = vec4(longest, 0.0, 1.0);
}
