// Декали в шейдере поверхности: декали из ячейки сетки, в которой точка
// (DecalGrid.hpp), и в чьих слоях объект, ложатся в поверхность до освещения - цвет, нормаль, шероховатость, металличность,
// свечение, - поэтому свет, тени и отражения видят их частью поверхности.
// shade() зовёт applyDecals сама; свой шейдер со своим освещением зовёт её
// перед ним.
#ifndef YQLORA_DECALS_GLSL
#define YQLORA_DECALS_GLSL

#include <yqlora/uniforms.glsl>

// Повторяют DecalTable и DecalGrid.hpp.
#define YQLORA_DECAL_TEXELS 6
#define YQLORA_DECALS_PER_ROW 128
#define YQLORA_DECAL_CELL_SIZE 2.0
#define YQLORA_DECAL_GRID_BUCKETS 16384u
#define YQLORA_DECAL_GRID_WIDTH 1024
// Номер "декалей в корзине больше нет": больше любого номера декали.
#define YQLORA_DECAL_NONE 0xFFFFFFFFu

// Декали кадра: по YQLORA_DECAL_TEXELS целых на декаль - три строки матрицы
// из мира в коробку декали -0.5..0.5, затем непрозрачность, порог гашения
// по углу, слой картинки, яркость свечения в нитах; затем насколько она
// меняет цвет, нормали, шероховатость, металличность; затем её слои.
layout(set = 0, binding = 11) uniform usampler2D decalTable;
// Сетка декалей в мире (DecalGrid.hpp): пары (начало, число) корзин, затем
// номера декалей по порядку наложения.
layout(set = 0, binding = 18) uniform usampler2D decalGrid;

// Слои декалей (DecalAtlas): цвет (sRGB) и покрытие, поверхность (нормаль
// xy, шероховатость, металличность), свечение (sRGB).
layout(set = 0, binding = 12) uniform sampler2DArray decalColor;
layout(set = 0, binding = 13) uniform sampler2DArray decalSurface;
layout(set = 0, binding = 14) uniform sampler2DArray decalEmission;

#ifdef YQLORA_FRAGMENT

uint decalGridWord(uint index)
{
    return texelFetch(decalGrid, ivec2(int(index % uint(YQLORA_DECAL_GRID_WIDTH)), int(index / uint(YQLORA_DECAL_GRID_WIDTH))), 0).r;
}

uvec4 decalTexel(int decal, int field)
{
    int column = (decal % YQLORA_DECALS_PER_ROW) * YQLORA_DECAL_TEXELS + field;

    return texelFetch(decalTable, ivec2(column, decal / YQLORA_DECALS_PER_ROW), 0);
}

// Корзина куба cell; повторяет decalBucket в DecalGrid.cpp (хэш Teschner
// и др., 2003).
uint decalBucket(ivec3 cell)
{
    uvec3 bits = uvec3(cell);

    return ((bits.x * 73856093u) ^ (bits.y * 19349663u) ^ (bits.z * 83492791u)) % YQLORA_DECAL_GRID_BUCKETS;
}

// Накладывает на поверхность декаль номер index; dx, dy - производные точки.
void applyDecal(inout Surface surface, int index, vec3 dx, vec3 dy)
{
    if ((decalTexel(index, 5).x & uint(object.layers)) == 0u) {
        return;
    }
    mat4 worldToDecal = transpose(mat4(
        uintBitsToFloat(decalTexel(index, 0)),
        uintBitsToFloat(decalTexel(index, 1)),
        uintBitsToFloat(decalTexel(index, 2)),
        vec4(0.0, 0.0, 0.0, 1.0)
    ));
    vec3 local = (worldToDecal * vec4(surface.position, 1.0)).xyz;
    if (any(greaterThan(abs(local), vec3(0.5)))) {
        return;
    }
    vec4 params = uintBitsToFloat(decalTexel(index, 3));
    vec4 affects = uintBitsToFloat(decalTexel(index, 4));
    // Проекция идёт вдоль -Z декали: поверхность, повёрнутая к ней,
    // смотрит в +Z. Строки матрицы - оси декали в мире.
    mat3 rows = transpose(mat3(worldToDecal));
    vec3 axisX = normalize(rows[0]);
    vec3 facing = normalize(rows[2]);
    float cosine = dot(surface.normal, facing);
    float fade = params.y > 0.0 ? smoothstep(0.0, params.y, cosine) : 1.0;
    // Картинка: x вправо, y вверх; строка 0 текстуры - верх картинки.
    vec3 uv = vec3(local.x + 0.5, 0.5 - local.y, params.z);
    vec2 uvDx = vec2(1.0, -1.0) * (mat3(worldToDecal) * dx).xy;
    vec2 uvDy = vec2(1.0, -1.0) * (mat3(worldToDecal) * dy).xy;
    vec4 color = textureGrad(decalColor, uv, uvDx, uvDy);
    float weight = color.a * params.x * fade;
    if (weight <= 0.0) {
        return;
    }
    vec4 data = textureGrad(decalSurface, uv, uvDx, uvDy);
    vec3 emission = textureGrad(decalEmission, uv, uvDx, uvDy).rgb;

    surface.baseColor = mix(surface.baseColor, color.rgb, weight * affects.x);
    // Нормаль картинки - в осях, которые декаль даёт поверхности:
    // касательная - её x, спроецированный на поверхность.
    vec2 tilt = data.xy * 2.0 - 1.0;
    vec3 tangent = axisX - surface.normal * dot(surface.normal, axisX);
    if (dot(tangent, tangent) > 1e-6) {
        tangent = normalize(tangent);
        vec3 bitangent = cross(surface.normal, tangent);
        vec3 tilted = normalize(tangent * tilt.x + bitangent * tilt.y
                                + surface.normal * sqrt(max(1.0 - dot(tilt, tilt), 0.0)));
        surface.normal = normalize(mix(surface.normal, tilted, weight * affects.y));
    }
    surface.roughness = mix(surface.roughness, data.z, weight * affects.z);
    surface.metallic = mix(surface.metallic, data.w, weight * affects.w);
    surface.emission += emission * params.w * weight;
}

void applyDecals(inout Surface surface)
{
    if (object.layers == 0) {
        return;
    }
    // Производные точки до ветвлений: в них они не определены. Картинка
    // декали - линейное преобразование точки, поэтому её производные -
    // производные точки той же матрицей.
    vec3 dx = dFdx(surface.position);
    vec3 dy = dFdy(surface.position);
    // Корзина своего куба и общая (декали шире предела кубов): номера в
    // обеих растут по порядку наложения, и они сливаются по номерам.
    uint bucket = decalBucket(ivec3(floor(surface.position / YQLORA_DECAL_CELL_SIZE)));
    uint cell = decalGridWord(bucket * 2u);
    uint cellEnd = cell + decalGridWord(bucket * 2u + 1u);
    uint wide = decalGridWord(YQLORA_DECAL_GRID_BUCKETS * 2u);
    uint wideEnd = wide + decalGridWord(YQLORA_DECAL_GRID_BUCKETS * 2u + 1u);
    while (cell < cellEnd || wide < wideEnd) {
        uint fromCell = cell < cellEnd ? decalGridWord(cell) : YQLORA_DECAL_NONE;
        uint fromWide = wide < wideEnd ? decalGridWord(wide) : YQLORA_DECAL_NONE;
        if (fromCell < fromWide) {
            applyDecal(surface, int(fromCell), dx, dy);
            ++cell;
        } else {
            applyDecal(surface, int(fromWide), dx, dy);
            ++wide;
        }
    }
}

#else

// В вершинной стадии (освещённые частицы) декалей нет.
void applyDecals(inout Surface surface)
{
}

#endif

#endif
