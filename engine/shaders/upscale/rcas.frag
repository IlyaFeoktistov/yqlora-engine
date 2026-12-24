#version 450

// Резкость AMD FSR 1 (RCAS) после растягивания: крест из пяти пикселей,
// усиление ограничено так, чтобы не было звона на краях.
#include "upscale.glsl"

AF4 FsrRcasLoadF(ASU2 p)
{
    return texelFetch(source, clamp(p, ivec2(0), textureSize(source, 0) - 1), 0);
}

void FsrRcasInputF(inout AF1 r, inout AF1 g, inout AF1 b)
{
}

#define FSR_RCAS_F 1
#include <ffx/ffx_fsr1.h>

void main()
{
    // То, что FsrRcasCon кладёт в con.x; остальное нужно только половинной точности.
    AU4 con = AU4(floatBitsToUint(exp2(-upscale.sharpnessStops)), 0u, 0u, 0u);
    AF3 color;
    FsrRcasF(color.r, color.g, color.b, AU2(gl_FragCoord.xy), con);
    fragColor = vec4(color, 1.0);
}
