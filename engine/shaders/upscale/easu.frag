#version 450

// Растягивание кадра AMD FSR 1 (EASU): по 12 соседним пикселям исходного
// кадра с учётом направления краёв, чтобы края не размывались.
#include "upscale.glsl"

// textureGather нет в OpenGL 3.3, поэтому четвёрка пикселей вокруг точки
// читается texelFetch; EASU спрашивает красный, зелёный и синий одной и той
// же четвёрки подряд, так что она читается один раз.
vec2 g_quadAt = vec2(-1.0);
vec4 g_quad[4];

void fetchQuad(vec2 p)
{
    if (p == g_quadAt) {
        return;
    }
    g_quadAt = p;
    ivec2 last = textureSize(source, 0) - 1;
    ivec2 base = ivec2(floor(p * upscale.inputSize - 0.5));
    // Порядок textureGather: (0, 1), (1, 1), (1, 0), (0, 0).
    g_quad[0] = texelFetch(source, clamp(base + ivec2(0, 1), ivec2(0), last), 0);
    g_quad[1] = texelFetch(source, clamp(base + ivec2(1, 1), ivec2(0), last), 0);
    g_quad[2] = texelFetch(source, clamp(base + ivec2(1, 0), ivec2(0), last), 0);
    g_quad[3] = texelFetch(source, clamp(base, ivec2(0), last), 0);
}

AF4 FsrEasuRF(AF2 p)
{
    fetchQuad(p);

    return AF4(g_quad[0].r, g_quad[1].r, g_quad[2].r, g_quad[3].r);
}

AF4 FsrEasuGF(AF2 p)
{
    fetchQuad(p);

    return AF4(g_quad[0].g, g_quad[1].g, g_quad[2].g, g_quad[3].g);
}

AF4 FsrEasuBF(AF2 p)
{
    fetchQuad(p);

    return AF4(g_quad[0].b, g_quad[1].b, g_quad[2].b, g_quad[3].b);
}

#define FSR_EASU_F 1
#include <ffx/ffx_fsr1.h>

void main()
{
    AU4 con0;
    AU4 con1;
    AU4 con2;
    AU4 con3;
    FsrEasuCon(
        con0,
        con1,
        con2,
        con3,
        upscale.inputSize.x,
        upscale.inputSize.y,
        upscale.inputSize.x,
        upscale.inputSize.y,
        upscale.outputSize.x,
        upscale.outputSize.y
    );
    AF3 color;
    FsrEasuF(color, AU2(gl_FragCoord.xy), con0, con1, con2, con3);
    fragColor = vec4(color, 1.0);
}
