// Векторы движения: вариант поверхностного шейдера с YQLORA_VELOCITY рисует
// вместо цвета сдвиг пикселя с прошлого кадра (DepthPrepass). Вершина
// считает своё место на экране сейчас и в прошлом кадре (standardVertex),
// shade() отдаёт разницу. Места 12 и 13 переменных между стадиями заняты
// этим вариантом: свои переменные шейдера - ниже.
#ifndef YQLORA_VELOCITY_GLSL
#define YQLORA_VELOCITY_GLSL

#ifdef YQLORA_VELOCITY

#define YQLORA_VELOCITY_CURRENT_LOCATION 12
#define YQLORA_VELOCITY_PREVIOUS_LOCATION 13

#ifdef YQLORA_VERTEX
layout(location = YQLORA_VELOCITY_CURRENT_LOCATION) out vec4 vCurrentClip;
layout(location = YQLORA_VELOCITY_PREVIOUS_LOCATION) out vec4 vPreviousClip;
#endif

#ifdef YQLORA_FRAGMENT
layout(location = YQLORA_VELOCITY_CURRENT_LOCATION) in vec4 vCurrentClip;
layout(location = YQLORA_VELOCITY_PREVIOUS_LOCATION) in vec4 vPreviousClip;

// Сдвиг пикселя с прошлого кадра в долях экрана (как uv), без дрожания
// проекции: точка прошлого кадра - uv минус он.
vec2 screenVelocity()
{
    vec2 current = vCurrentClip.xy / vCurrentClip.w;
    vec2 previous = vPreviousClip.xy / vPreviousClip.w;

    return (current - previous) * 0.5;
}
#endif

#endif

#endif
