// Декали в шейдере поверхности: декали объекта (блок Object) ложатся в
// поверхность до освещения - цвет, нормаль, шероховатость, металличность,
// свечение, - поэтому свет, тени и отражения видят их частью поверхности.
// shade() зовёт applyDecals сама; свой шейдер со своим освещением зовёт её
// перед ним.
#ifndef YQLORA_DECALS_GLSL
#define YQLORA_DECALS_GLSL

#include <yqlora/uniforms.glsl>

#define YQLORA_MAX_FRAME_DECALS 128
// Упаковка номеров в object.decals (kDecalsPerInt, kDecalIndexBits).
#define YQLORA_DECALS_PER_INT 4
#define YQLORA_DECAL_INDEX_BITS 8
#define YQLORA_DECAL_INDEX_MASK 0xFF

struct DecalEntry {
    // Из мира в коробку декали -0.5..0.5.
    mat4 worldToDecal;
    // x - непрозрачность, y - порог гашения по углу, z - слой в массивах,
    // w - яркость свечения в нитах.
    vec4 params;
    // Насколько меняет цвет, нормали, шероховатость, металличность.
    vec4 affects;
};

layout(set = 0, binding = 11, std140) uniform Decals {
    DecalEntry decals[YQLORA_MAX_FRAME_DECALS];
} decalData;

// Слои декалей (DecalAtlas): цвет (sRGB) и покрытие, поверхность (нормаль
// xy, шероховатость, металличность), свечение (sRGB).
layout(set = 0, binding = 12) uniform sampler2DArray decalColor;
layout(set = 0, binding = 13) uniform sampler2DArray decalSurface;
layout(set = 0, binding = 14) uniform sampler2DArray decalEmission;

#ifdef YQLORA_FRAGMENT

// Номер i-й декали объекта.
int objectDecal(int i)
{
    int cell = object.decals[i / YQLORA_DECALS_PER_INT];

    return (cell >> (YQLORA_DECAL_INDEX_BITS * (i % YQLORA_DECALS_PER_INT))) & YQLORA_DECAL_INDEX_MASK;
}

void applyDecals(inout Surface surface)
{
    if (object.decalCount == 0) {
        return;
    }
    // Производные точки до ветвлений: в них они не определены. Картинка
    // декали - линейное преобразование точки, поэтому её производные -
    // производные точки той же матрицей.
    vec3 dx = dFdx(surface.position);
    vec3 dy = dFdy(surface.position);
    for (int i = 0; i < object.decalCount; ++i) {
        DecalEntry decal = decalData.decals[objectDecal(i)];
        vec3 local = (decal.worldToDecal * vec4(surface.position, 1.0)).xyz;
        if (any(greaterThan(abs(local), vec3(0.5)))) {
            continue;
        }
        // Проекция идёт вдоль -Z декали: поверхность, повёрнутая к ней,
        // смотрит в +Z. Строки матрицы - оси декали в мире.
        mat3 rows = transpose(mat3(decal.worldToDecal));
        vec3 axisX = normalize(rows[0]);
        vec3 facing = normalize(rows[2]);
        float cosine = dot(surface.normal, facing);
        float fade = decal.params.y > 0.0 ? smoothstep(0.0, decal.params.y, cosine) : 1.0;
        // Картинка: x вправо, y вверх; строка 0 текстуры - верх картинки.
        vec3 uv = vec3(local.x + 0.5, 0.5 - local.y, decal.params.z);
        vec2 uvDx = vec2(1.0, -1.0) * (mat3(decal.worldToDecal) * dx).xy;
        vec2 uvDy = vec2(1.0, -1.0) * (mat3(decal.worldToDecal) * dy).xy;
        vec4 color = textureGrad(decalColor, uv, uvDx, uvDy);
        float weight = color.a * decal.params.x * fade;
        if (weight <= 0.0) {
            continue;
        }
        vec4 data = textureGrad(decalSurface, uv, uvDx, uvDy);
        vec3 emission = textureGrad(decalEmission, uv, uvDx, uvDy).rgb;

        surface.baseColor = mix(surface.baseColor, color.rgb, weight * decal.affects.x);
        // Нормаль картинки - в осях, которые декаль даёт поверхности:
        // касательная - её x, спроецированный на поверхность.
        vec2 tilt = data.xy * 2.0 - 1.0;
        vec3 tangent = axisX - surface.normal * dot(surface.normal, axisX);
        if (dot(tangent, tangent) > 1e-6) {
            tangent = normalize(tangent);
            vec3 bitangent = cross(surface.normal, tangent);
            vec3 tilted = normalize(tangent * tilt.x + bitangent * tilt.y
                                    + surface.normal * sqrt(max(1.0 - dot(tilt, tilt), 0.0)));
            surface.normal = normalize(mix(surface.normal, tilted, weight * decal.affects.y));
        }
        surface.roughness = mix(surface.roughness, data.z, weight * decal.affects.z);
        surface.metallic = mix(surface.metallic, data.w, weight * decal.affects.w);
        surface.emission += emission * decal.params.w * weight;
    }
}

#else

// В вершинной стадии (освещённые частицы) декалей нет.
void applyDecals(inout Surface surface)
{
}

#endif

#endif
