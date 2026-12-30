// Меш экземплярами: вариант шейдера с YQLORA_INSTANCED рисует один меш
// много раз, у каждого экземпляра своя матрица в осях владельца (блок
// Object) и свой оттенок (MeshInstance). Вершину ведёт standardVertex,
// оттенок умножает базовый цвет в shade(). Место 11 переменных между
// стадиями занято этим вариантом: свои переменные шейдера - ниже.
#ifndef YQLORA_INSTANCE_GLSL
#define YQLORA_INSTANCE_GLSL

#include <yqlora/uniforms.glsl>
#include <yqlora/vertex.glsl>

#define YQLORA_INSTANCE_TINT_VARYING 11

#ifdef YQLORA_INSTANCED

#ifndef YQLORA_FRAGMENT
layout(location = YQLORA_INSTANCE_ROW0_LOCATION) in vec4 aInstanceRow0;
layout(location = YQLORA_INSTANCE_ROW1_LOCATION) in vec4 aInstanceRow1;
layout(location = YQLORA_INSTANCE_ROW2_LOCATION) in vec4 aInstanceRow2;
layout(location = YQLORA_INSTANCE_TINT_LOCATION) in vec4 aInstanceTint;

// Матрица экземпляра в осях владельца, как она записана.
mat4 instanceMatrix()
{
    return transpose(mat4(aInstanceRow0, aInstanceRow1, aInstanceRow2, vec4(0.0, 0.0, 0.0, 1.0)));
}

// Доля размера, которая остаётся экземпляру по исчезанию: 1 ближе
// fadeRange.x, 0 дальше fadeRange.y от точки блока Object.
float instanceFade(mat4 instance)
{
    if (object.fadeRange.y <= 0.0) {
        return 1.0;
    }
    vec3 position = (object.model * instance[3]).xyz;

    return 1.0 - smoothstep(object.fadeRange.x, object.fadeRange.y, distance(position, object.fadeCamera.xyz));
}

// Та же матрица, сжатая к точке экземпляра по исчезанию: за концом
// исчезания все вершины в одной точке, и треугольников не видно.
mat4 fadedInstanceMatrix()
{
    mat4 instance = instanceMatrix();
    float keep = instanceFade(instance);
    instance[0] *= keep;
    instance[1] *= keep;
    instance[2] *= keep;

    return instance;
}
#endif

// Оттенок экземпляра и, в w, его растворение уровня детализации
// (MeshInstance::tint).
#ifdef YQLORA_VERTEX
layout(location = YQLORA_INSTANCE_TINT_VARYING) out vec4 vInstanceTint;
#endif

#ifdef YQLORA_FRAGMENT
layout(location = YQLORA_INSTANCE_TINT_VARYING) in vec4 vInstanceTint;
#endif

#endif

// Оттенок экземпляра, на который умножается базовый цвет; у обычного
// меша (и вне стадии фрагментов) - белый.
vec3 instanceTint()
{
#if defined(YQLORA_INSTANCED) && defined(YQLORA_FRAGMENT)
    return vInstanceTint.rgb;
#else
    return vec3(1.0);
#endif
}

// Растворение уровня детализации фрагмента: у экземпляра - своё (w оттенка,
// 1 - нет своего, тогда элемента), у остальных - элемента.
float lodFadeOfFragment()
{
#if defined(YQLORA_INSTANCED) && defined(YQLORA_FRAGMENT)
    return vInstanceTint.w != 1.0 ? vInstanceTint.w : object.lodFade;
#else
    return object.lodFade;
#endif
}

// Отбрасывает фрагмент, которого нет у уровня в полосе растворения.
void discardLodFade()
{
    discardLodFadeAt(lodFadeOfFragment());
}

#endif
