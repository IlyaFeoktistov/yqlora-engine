// Всё для шейдера частиц (.yshader): блоки движка, освещение, данные
// экземпляра частицы и вершины квадрата или меша частицы. Шейдер, который
// подключает этот файл, - шейдер частиц: им рисует эмиттер, один
// инстансный вызов на все его частицы. Стадию выбирает определение
// YQLORA_VERTEX или YQLORA_FRAGMENT, его ставит движок.
#ifndef YQLORA_PARTICLES_GLSL
#define YQLORA_PARTICLES_GLSL

#include <yqlora/lighting.glsl>
#include <yqlora/uniforms.glsl>
#include <yqlora/vertex.glsl>

// Как рисуется частица (ParticleRender).
#define YQLORA_PARTICLE_BILLBOARD 0
#define YQLORA_PARTICLE_STRETCHED 1
#define YQLORA_PARTICLE_HORIZONTAL 2
#define YQLORA_PARTICLE_MESH 3

// Эмиттер, которым рисуют.
layout(set = 3, binding = 2, std140) uniform Particles {
    // Из пространства частиц в мир: единичная у World, мир узла у Local.
    mat4 model;
    // Сетка кадров текстуры (SpriteSheet): столбцы, строки.
    vec2 sheetGrid;
    // Вытянутая частица длиннее на скорость, умноженную на stretch секунд.
    float stretch;
    int mode;
} particles;

#ifdef YQLORA_VERTEX

// Вершины меша частицы (только в режиме меша; квадрат строится из gl_VertexIndex).
layout(location = YQLORA_POSITION_LOCATION) in vec3 aPosition;
layout(location = YQLORA_NORMAL_LOCATION) in vec3 aNormal;
layout(location = YQLORA_UV0_LOCATION) in vec2 aUv0;

// Данные экземпляра (ParticleInstance): положение и размер, цвет, скорость
// и поворот, кадр и доля прожитого. Положение и скорость - в пространстве
// частиц.
layout(location = YQLORA_PARTICLE_POSITION_SIZE_LOCATION) in vec4 iPositionSize;
layout(location = YQLORA_PARTICLE_COLOR_LOCATION) in vec4 iColor;
layout(location = YQLORA_PARTICLE_VELOCITY_ROTATION_LOCATION) in vec4 iVelocityRotation;
layout(location = YQLORA_PARTICLE_FRAME_LIFE_LOCATION) in vec4 iFrameLife;

layout(location = 0) out vec3 vWorldPosition;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec2 vUv0;
layout(location = 3) out vec4 vColor;
layout(location = 4) out float vLife;

// Угол квадрата из двух треугольников: -0.5..0.5 по обеим осям.
vec2 quadCorner()
{
    const vec2 corners[6] = vec2[6](
        vec2(-0.5, -0.5), vec2(0.5, -0.5), vec2(0.5, 0.5),
        vec2(-0.5, -0.5), vec2(0.5, 0.5), vec2(-0.5, 0.5)
    );

    return corners[gl_VertexIndex % 6];
}

vec2 rotated(vec2 point, float angle)
{
    float c = cos(angle);
    float s = sin(angle);

    return vec2(c * point.x - s * point.y, s * point.x + c * point.y);
}

// Ось камеры в мире: направление clipAxis экрана через обратную матрицу
// вида и проекции (у направления w = 0, поэтому перспектива не мешает).
vec3 cameraAxis(vec4 clipAxis)
{
    return normalize((view.inverseViewProjection * clipAxis).xyz);
}

// Вершина частицы в мир и на экран.
void particleVertex()
{
    vec3 center = (particles.model * vec4(iPositionSize.xyz, 1.0)).xyz;
    vec3 velocity = mat3(particles.model) * iVelocityRotation.xyz;
    float size = iPositionSize.w;
    float rotation = iVelocityRotation.w;
    vec2 corner = quadCorner();
    vec3 world;
    vec3 normal = normalize(view.cameraPosition - center);
    vec2 uv = vec2(corner.x + 0.5, 0.5 - corner.y);
    if (particles.mode == YQLORA_PARTICLE_MESH) {
        vec2 turned = rotated(aPosition.xz, rotation);
        world = center + mat3(particles.model) * vec3(turned.x, aPosition.y, turned.y) * size;
        vec2 turnedNormal = rotated(aNormal.xz, rotation);
        normal = normalize(mat3(particles.model) * vec3(turnedNormal.x, aNormal.y, turnedNormal.y));
        uv = aUv0;
    } else if (particles.mode == YQLORA_PARTICLE_HORIZONTAL) {
        vec2 turned = rotated(corner, rotation) * size;
        world = center + vec3(turned.x, 0.0, -turned.y);
        normal = vec3(0.0, 1.0, 0.0);
    } else if (particles.mode == YQLORA_PARTICLE_STRETCHED && dot(velocity, velocity) > 0.0) {
        // Вдоль скорости, лицом к камере насколько можно.
        vec3 along = normalize(velocity);
        vec3 across = cross(along, normal);
        across = dot(across, across) > 0.0 ? normalize(across) : cameraAxis(vec4(1.0, 0.0, 0.0, 0.0));
        float length = size + particles.stretch * sqrt(dot(velocity, velocity));
        world = center + across * corner.x * size + along * corner.y * length;
    } else {
        vec2 turned = rotated(corner, rotation) * size;
        world = center + cameraAxis(vec4(1.0, 0.0, 0.0, 0.0)) * turned.x
                + cameraAxis(vec4(0.0, 1.0, 0.0, 0.0)) * turned.y;
    }
    // Кадр сетки: слева направо, сверху вниз.
    float frameIndex = iFrameLife.x;
    vec2 cell = vec2(mod(frameIndex, particles.sheetGrid.x), floor(frameIndex / particles.sheetGrid.x));
    vWorldPosition = world;
    vNormal = normal;
    vUv0 = (uv + cell) / particles.sheetGrid;
    vColor = iColor;
    vLife = iFrameLife.y;
    gl_Position = view.viewProjection * vec4(world, 1.0);
}

#endif

#ifdef YQLORA_FRAGMENT

layout(location = 0) in vec3 vWorldPosition;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec2 vUv0;
layout(location = 3) in vec4 vColor;
layout(location = 4) in float vLife;

layout(location = 0) out vec4 fragColor;

#endif

#endif
