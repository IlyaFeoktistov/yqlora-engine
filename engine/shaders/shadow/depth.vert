#version 450

// Глубина меша в карту теней: блок View несёт матрицу карты (каскада или
// плитки), а не камеры.
#include <yqlora/instance.glsl>
#include <yqlora/uniforms.glsl>
#include <yqlora/vertex.glsl>

layout(location = YQLORA_POSITION_LOCATION) in vec3 position;
#ifdef YQLORA_SKINNED
layout(location = YQLORA_JOINTS_LOCATION) in vec4 joints;
layout(location = YQLORA_WEIGHTS_LOCATION) in vec4 weights;
#endif

void main()
{
#ifdef YQLORA_SKINNED
    mat4 bones = skin.bones[int(joints.x)] * weights.x + skin.bones[int(joints.y)] * weights.y
                 + skin.bones[int(joints.z)] * weights.z + skin.bones[int(joints.w)] * weights.w;
    gl_Position = view.viewProjection * object.model * bones * vec4(position, 1.0);
#elif defined(YQLORA_INSTANCED)
    vInstanceTint = aInstanceTint;
    gl_Position = view.viewProjection * object.model * fadedInstanceMatrix() * vec4(position, 1.0);
#else
    gl_Position = view.viewProjection * object.model * vec4(position, 1.0);
#endif
}
