// Свой эффект постобработки игры: шейдер, подключивший этот файл, рисуется
// по всему кадру (PostProcessEffect). Вершины даёт этот файл, свой шейдер
// пишет только фрагментную стадию:
//
//   void main()
//   {
//       vec4 color = postInput(postUv());
//       postOutput(vec4(1.0 - color.rgb, color.a));
//   }
//
// До тональной компрессии (BeforeToneMap) кадр - линейный HDR с
// экспозицией, после (AfterToneMap) - картинка в sRGB. postOutput смешивает
// результат с кадром до эффекта по его intensity.
#ifndef YQLORA_POST_GLSL
#define YQLORA_POST_GLSL

#include <yqlora/uniforms.glsl>

#ifdef YQLORA_VERTEX

layout(location = 0) out vec2 vPostUv;

void main()
{
    vPostUv = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    gl_Position = vec4(vPostUv * 2.0 - 1.0, 0.0, 1.0);
}

#endif

#ifdef YQLORA_FRAGMENT

layout(location = 0) in vec2 vPostUv;

// Кадр до эффекта, глубина сцены и векторы движения (сдвиг пикселя с
// прошлого кадра в долях экрана; где их нет - 0), см. EngineUniforms.hpp.
layout(set = 1, binding = 9) uniform sampler2D postColor;
layout(set = 1, binding = 10) uniform sampler2D postDepth;
layout(set = 1, binding = 11) uniform sampler2D postVelocity;

layout(set = 1, binding = 12, std140) uniform Post {
    // Пиксели кадра.
    vec2 screenSize;
    // Доля эффекта: 0 - кадр как был, 1 - эффект целиком.
    float intensity;
} post;

layout(location = 0) out vec4 fragColor;

vec2 postUv()
{
    return vPostUv;
}

vec4 postInput(vec2 uv)
{
    return texture(postColor, uv);
}

// Глубина 0..1 (1 - дальняя плоскость, небо).
float postDepthAt(vec2 uv)
{
    return texture(postDepth, uv).r;
}

vec2 postMotion(vec2 uv)
{
    vec2 motion = texture(postVelocity, uv).rg;

    // VelocityPass::kNoVelocity: вектора нет.
    return motion.x >= 32.0 ? vec2(0.0) : motion;
}

void postOutput(vec4 color)
{
    fragColor = mix(texture(postColor, vPostUv), color, post.intensity);
}

#endif

#endif
