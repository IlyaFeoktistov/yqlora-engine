// Вес зоны (ZoneShape) в точке, как zoneWeight в C++: 1 внутри формы,
// линейно до 0 по краю blendDistance (метры мира) снаружи. Форма - в осях
// узла: worldToLocal переводит в них точку, localToWorld - ближайшую точку
// формы обратно, чтобы край мерился в метрах мира.
#ifndef YQLORA_ZONE_GLSL
#define YQLORA_ZONE_GLSL

// ZoneShapeType.
const int kZoneShapeGlobal = 0;
const int kZoneShapeBox = 1;
const int kZoneShapeSphere = 2;

float zoneWeight(
    int type,
    mat4 worldToLocal,
    mat4 localToWorld,
    vec3 halfSize,
    float radius,
    float blendDistance,
    vec3 position
)
{
    if (type == kZoneShapeGlobal) {
        return 1.0;
    }
    vec3 local = (worldToLocal * vec4(position, 1.0)).xyz;
    vec3 closest = local;
    if (type == kZoneShapeBox) {
        closest = clamp(local, -halfSize, halfSize);
    } else if (length(local) > radius) {
        closest = local * (radius / length(local));
    }
    if (closest == local) {
        return 1.0;
    }
    if (blendDistance <= 0.0) {
        return 0.0;
    }
    float outside = length(position - (localToWorld * vec4(closest, 1.0)).xyz);

    return clamp(1.0 - outside / blendDistance, 0.0, 1.0);
}

#endif
