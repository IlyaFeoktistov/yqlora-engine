// Всё для обычного освещённого шейдера в одном файле (.yshader): блоки
// движка, освещение, входы вершин и переменные между стадиями. Стадию
// выбирает определение YQLORA_VERTEX или YQLORA_FRAGMENT, его ставит движок.
#ifndef YQLORA_STANDARD_GLSL
#define YQLORA_STANDARD_GLSL

#include <yqlora/instance.glsl>
#include <yqlora/lighting.glsl>
#include <yqlora/uniforms.glsl>
#include <yqlora/velocity.glsl>
#include <yqlora/vertex.glsl>
#include <yqlora/wind.glsl>

#ifdef YQLORA_VERTEX

// Одна и та же вершина в разных вариантах шейдера (цвет, глубина, векторы
// движения) ложится в ту же глубину: основной проход сравнивает свою
// глубину с той, что нарисовал предпроход.
invariant gl_Position;

layout(location = YQLORA_POSITION_LOCATION) in vec3 aPosition;
layout(location = YQLORA_NORMAL_LOCATION) in vec3 aNormal;
layout(location = YQLORA_UV0_LOCATION) in vec2 aUv0;
layout(location = YQLORA_TANGENT_LOCATION) in vec4 aTangent;
#ifdef YQLORA_SKINNED
layout(location = YQLORA_JOINTS_LOCATION) in vec4 aJoints;
layout(location = YQLORA_WEIGHTS_LOCATION) in vec4 aWeights;
#endif

layout(location = 0) out vec3 vWorldPosition;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec2 vUv0;
// Касательная в мире и знак бинормали: bitangent = cross(normal, xyz) * w.
layout(location = 3) out vec4 vTangent;

#ifdef YQLORA_SKINNED
// Матрица вершины по её костям и весам (сумма весов - 1).
mat4 skinMatrix()
{
    return skin.bones[int(aJoints.x)] * aWeights.x + skin.bones[int(aJoints.y)] * aWeights.y
           + skin.bones[int(aJoints.z)] * aWeights.z + skin.bones[int(aJoints.w)] * aWeights.w;
}

#ifdef YQLORA_VELOCITY
mat4 previousSkinMatrix()
{
    return previousSkin.bones[int(aJoints.x)] * aWeights.x + previousSkin.bones[int(aJoints.y)] * aWeights.y
           + previousSkin.bones[int(aJoints.z)] * aWeights.z + previousSkin.bones[int(aJoints.w)] * aWeights.w;
}
#endif
#endif

// Вершина меша в мир и на экран; у меша со скином - сначала по костям.
// Свой шейдер поверхности, который зовёт её, гнётся без правок.
// windFlexibility - насколько меш гнётся ветром (windBend): 0 - стоит,
// 1 - трава; корень - начало экземпляра или объекта.
void standardVertex(float windFlexibility)
{
    vec4 root = vec4(0.0, 0.0, 0.0, 1.0);
#ifdef YQLORA_SKINNED
    mat4 bones = skinMatrix();
    vec4 local = bones * vec4(aPosition, 1.0);
    // Кости поворачивают, а неравномерно не растягивают: нормали и
    // касательные идут той же матрицей, без обратной транспонированной.
    vec3 normal = mat3(bones) * aNormal;
    vec3 tangent = mat3(bones) * aTangent.xyz;
#elif defined(YQLORA_INSTANCED)
    // Нормали - по матрице экземпляра без исчезания: сжатие к нулю её
    // не обратило бы.
    mat4 instance = fadedInstanceMatrix();
    mat3 turn = mat3(instanceMatrix());
    vec4 local = instance * vec4(aPosition, 1.0);
    vec3 normal = transpose(inverse(turn)) * aNormal;
    vec3 tangent = turn * aTangent.xyz;
    vInstanceTint = aInstanceTint;
    root = instance[3];
#else
    vec4 local = vec4(aPosition, 1.0);
    vec3 normal = aNormal;
    vec3 tangent = aTangent.xyz;
#endif
    vec4 world = object.model * local;
    if (windFlexibility > 0.0) {
        world.xyz = windBend(world.xyz, (object.model * root).xyz, windFlexibility);
    }
    vWorldPosition = world.xyz;
    vNormal = mat3(object.normalMatrix) * normal;
    vUv0 = aUv0;
    vTangent = vec4(mat3(object.model) * tangent, aTangent.w);
    gl_Position = view.viewProjection * world;
#ifdef YQLORA_VELOCITY
#ifdef YQLORA_SKINNED
    vec4 previousLocal = previousSkinMatrix() * vec4(aPosition, 1.0);
#elif defined(YQLORA_INSTANCED)
    vec4 previousLocal = local;
#else
    vec4 previousLocal = vec4(aPosition, 1.0);
#endif
    vec4 previousWorld = object.previousModel * previousLocal;
    if (windFlexibility > 0.0) {
        // Где ветер держал вершину в прошлом кадре: иначе качание без
        // векторов движения размазалось бы сглаживанием.
        previousWorld.xyz = windBendAt(
            previousWorld.xyz,
            (object.previousModel * root).xyz,
            windFlexibility,
            frame.previousTime
        );
    }
    vCurrentClip = view.unjitteredViewProjection * world;
    vPreviousClip = view.previousViewProjection * previousWorld;
#endif
}

void standardVertex()
{
    standardVertex(0.0);
}

#endif

#ifdef YQLORA_FRAGMENT

layout(location = 0) in vec3 vWorldPosition;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec2 vUv0;
layout(location = 3) in vec4 vTangent;

layout(location = 0) out vec4 fragColor;

// 1 у лицевой грани, -1 у задней: её видно только у материала без отсечения
// (cull none), и освещается она со своей стороны.
float faceSign()
{
    return gl_FrontFacing ? 1.0 : -1.0;
}

// Нормаль меша в точке фрагмента, к видимой стороне грани.
vec3 surfaceNormal()
{
    return normalize(vNormal) * faceSign();
}

// Поверхность в точке фрагмента; остальное - как в defaultSurface(position, normal).
Surface defaultSurface()
{
    return defaultSurface(vWorldPosition, surfaceNormal());
}

// Короче этого касательная считается вырожденной (меш без касательных).
const float YQLORA_MIN_TANGENT_LENGTH = 0.0001;

// Касательное пространство фрагмента в мире: столбцы - касательная,
// бинормаль, нормаль. У меша без касательных - любой базис вокруг нормали.
mat3 tangentFrame()
{
    vec3 normal = surfaceNormal();
    vec3 tangent = vTangent.xyz - normal * dot(normal, vTangent.xyz);
    if (dot(tangent, tangent) < YQLORA_MIN_TANGENT_LENGTH) {
        tangent = abs(normal.x) < 0.9 ? cross(normal, vec3(1.0, 0.0, 0.0)) : cross(normal, vec3(0.0, 1.0, 0.0));
    }
    tangent = normalize(tangent);
    // У задней грани нормаль развёрнута, а касательная и бинормаль в мире
    // те же: знак меняется, чтобы cross(normal, tangent) не перевернул
    // бинормаль.
    float handedness = (vTangent.w < 0.0 ? -1.0 : 1.0) * faceSign();

    return mat3(tangent, cross(normal, tangent) * handedness, normal);
}

// Нормаль в мире из значения карты нормалей (касательное пространство,
// +Y вверх, как в glTF); scale усиливает наклон, 0 - нормаль меша. Берутся
// только X и Y, Z восстанавливается: подготовленная карта нормалей хранит
// два канала (BC5), и синий в ней 0. Карты нормалей читаются только так.
vec3 normalFromMap(vec3 sampled, float scale)
{
    vec3 normal;
    normal.xy = sampled.xy * 2.0 - 1.0;
    normal.z = sqrt(max(1.0 - dot(normal.xy, normal.xy), 0.0));
    normal.xy *= scale;

    return normalize(tangentFrame() * normal);
}

// Шаги параллакса: вдоль поверхности их нужно больше, чем при взгляде сверху.
const float YQLORA_PARALLAX_MIN_STEPS = 8.0;
const float YQLORA_PARALLAX_MAX_STEPS = 32.0;

// Parallax occlusion mapping: текстурные координаты точки, которую видно
// сквозь рельеф карты высот (1 - верх, 0 - глубина depth в единицах UV).
// depth 0 - параллакса нет, и ничего не считается.
vec2 parallaxUv(sampler2D heightMap, vec2 uv, float depth)
{
    if (depth <= 0.0) {
        return uv;
    }
    vec3 toView = normalize(transpose(tangentFrame()) * (view.cameraPosition - vWorldPosition));
    float steps = mix(YQLORA_PARALLAX_MAX_STEPS, YQLORA_PARALLAX_MIN_STEPS, abs(toView.z));
    float layer = 1.0 / steps;
    vec2 shift = toView.xy / max(toView.z, YQLORA_MIN_TANGENT_LENGTH) * depth / steps;
    float rayDepth = 0.0;
    float surfaceDepth = 1.0 - texture(heightMap, uv).r;
    vec2 previousUv = uv;
    float previousGap = surfaceDepth;
    for (float i = 0.0; i < YQLORA_PARALLAX_MAX_STEPS && rayDepth < surfaceDepth; i += 1.0) {
        previousUv = uv;
        previousGap = surfaceDepth - rayDepth;
        uv -= shift;
        rayDepth += layer;
        surfaceDepth = 1.0 - texture(heightMap, uv).r;
    }
    // Между двумя последними шагами - по линейной интерполяции.
    float gap = surfaceDepth - rayDepth;
    float weight = gap / (gap - previousGap);

    return mix(uv, previousUv, clamp(weight, 0.0, 1.0));
}

#endif

#endif
