// Шейдер декали: шейдер, подключивший этот файл, движок считает шейдером
// декали, а его материал годится только декалям (Decal::material). Шейдер
// пишет одну функцию - поверхность декали в точке её картинки:
//
//   DecalSurface decalSurface(vec2 uv)
//   {
//       DecalSurface surface = defaultDecalSurface();
//       vec4 color = texture(baseColorMap, uv);
//       surface.baseColor = color.rgb;
//       surface.mask = color.a;
//       return surface;
//   }
//
// uv (0, 0) - левый верхний угол картинки, как у текстур. Поверхность не
// считается в каждом кадре: движок запекает её в слои декалей, когда
// материал (или его текстуры) меняется, а ложится она в шейдере
// поверхности (decals.glsl).
//
// Какие каналы поверхности под декалью она меняет - числа материала:
// affectsColor, affectsNormal, affectsRoughness, affectsMetallic (0..1,
// без поля - 1) и emissionIntensity (яркость свечения в нитах, без поля -
// 0).
#ifndef YQLORA_DECAL_GLSL
#define YQLORA_DECAL_GLSL

struct DecalSurface {
    // Линейный цвет.
    vec3 baseColor;
    // Покрытие: 0 - декали здесь нет, 1 - она целиком.
    float mask;
    // В пространстве картинки: x - вправо, y - вверх, z - к тому, кто
    // проецирует; (0, 0, 1) - нормаль поверхности как есть.
    vec3 normal;
    float roughness;
    float metallic;
    // Цвет свечения 0..1, его яркость - emissionIntensity материала.
    vec3 emission;
};

DecalSurface defaultDecalSurface()
{
    DecalSurface surface;
    surface.baseColor = vec3(1.0);
    surface.mask = 1.0;
    surface.normal = vec3(0.0, 0.0, 1.0);
    surface.roughness = 0.5;
    surface.metallic = 0.0;
    surface.emission = vec3(0.0);

    return surface;
}

DecalSurface decalSurface(vec2 uv);

// Какой слой запекается: повторяет DecalBakeUniforms в DecalAtlas.cpp.
#define YQLORA_DECAL_COLOR_LAYER 0
#define YQLORA_DECAL_SURFACE_LAYER 1
#define YQLORA_DECAL_EMISSION_LAYER 2

#ifdef YQLORA_VERTEX

layout(location = 0) out vec2 vDecalUv;

void main()
{
    vec2 corner = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    // Строка 0 слоя - низ цели (y = -1), а текстуры читают её при v = 0:
    // uv цели и uv чтения совпадают.
    vDecalUv = corner;
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}

#endif

#ifdef YQLORA_FRAGMENT

layout(location = 0) in vec2 vDecalUv;

layout(set = 1, binding = 18, std140) uniform DecalBake {
    int layer;
} decalBake;

layout(location = 0) out vec4 fragColor;

void main()
{
    DecalSurface surface = decalSurface(vDecalUv);
    if (decalBake.layer == YQLORA_DECAL_COLOR_LAYER) {
        fragColor = vec4(surface.baseColor, clamp(surface.mask, 0.0, 1.0));
    } else if (decalBake.layer == YQLORA_DECAL_SURFACE_LAYER) {
        vec3 normal = normalize(surface.normal);
        fragColor = vec4(normal.xy * 0.5 + 0.5, clamp(surface.roughness, 0.0, 1.0), clamp(surface.metallic, 0.0, 1.0));
    } else {
        fragColor = vec4(clamp(surface.emission, 0.0, 1.0), 1.0);
    }
}

#endif

#endif
