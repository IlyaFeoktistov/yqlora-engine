// Ветер сцены на видеокарте: то же поле, что WindSystem::velocityAt в C++
// (src/wind/WindZone.cpp), из зон блока Frame. Формула записана дважды;
// тест на OpenGL сверяет их в сотне точек. Время - игры сцены (frame.time).
//
//   vec3 world = windBend(worldPosition, root, flexibility);
#ifndef YQLORA_WIND_GLSL
#define YQLORA_WIND_GLSL

#include <yqlora/noise.glsl>
#include <yqlora/uniforms.glsl>
#include <yqlora/zone.glsl>

// Постоянные - как в WindZone.cpp.
const float kWindSecondsPerMinute = 60.0;
const float kWindStillSpeed = 1e-4;
const float kWindGustCalm = 0.0;
const float kWindGustPeak = 0.5;
const float kWindMinNoiseScale = 0.1;
const vec3 kWindTurbulenceY = vec3(173.0, 0.0, 0.0);
const vec3 kWindTurbulenceZ = vec3(0.0, 311.0, 0.0);
const vec3 kWindGustOffset = vec3(0.0, 0.0, 457.0);

// Наклон стебля, радианы на 1 м/с ветра при гибкости 1: трава при 3 м/с
// клонится градусов на 14, на порыве - на 25.
const float kWindLeanPerSpeed = 0.08;
// Больше растение не клонится, как бы ни дуло.
const float kWindMaxLean = 1.2;
// Метры: ниже этой высоты над корнем стебель почти не гнётся, выше
// клонится целиком, поэтому изгиб идёт дугой от корня.
const float kWindBendBase = 0.1;
// Растение колышется около своего наклона: доля наклона и раз в секунду.
// Фаза своя у каждого корня, поэтому луг колышется вразнобой.
const float kWindFlutterShare = 0.35;
const float kWindFlutterHertz = 1.6;
const float kWindTwoPi = 6.2831853;
const vec2 kWindPhaseHash = vec2(12.9898, 78.233);
const float kWindPhaseScale = 43758.5453;

float windNoise(fnl_state state, vec3 point)
{
    return fnlGetNoise3D(state, point.x, point.y, point.z);
}

// Скорость ветра зоны zone в точке point (мир) в момент time, м/с.
vec3 windZoneVelocity(WindZone zone, vec3 point, float time)
{
    float weight = zoneWeight(
        zone.type,
        zone.worldToLocal,
        zone.localToWorld,
        zone.halfSize,
        zone.radius,
        zone.blendDistance,
        point
    );
    if (weight <= 0.0 || zone.speed == 0.0) {
        return vec3(0.0);
    }
    vec3 center = zone.localToWorld[3].xyz;
    vec3 direction = normalize(-zone.localToWorld[2].xyz);
    vec2 across = vec2(dot(point, normalize(zone.localToWorld[0].xyz)), dot(point, normalize(zone.localToWorld[1].xyz)));
    if (zone.radial != 0) {
        vec3 outward = point - center;
        float reach = length(outward);
        direction = reach > 0.0 ? outward / reach : vec3(0.0);
        across = vec2(0.0);
    }
    float magnitude = abs(zone.speed);
    vec3 flow = direction * zone.speed;
    float travel = magnitude > kWindStillSpeed ? dot(point - center, flow) / (magnitude * magnitude) : 0.0;
    float minuteRate = zone.gustFrequency / kWindSecondsPerMinute;

    fnl_state state = fnlCreateState(zone.seed);
    state.noise_type = FNL_NOISE_OPENSIMPLEX2;
    state.frequency = 1.0;
    vec3 gustPoint = vec3(across / max(zone.gustScale, kWindMinNoiseScale), (time - travel) * minuteRate);
    float gust = smoothstep(kWindGustCalm, kWindGustPeak, windNoise(state, gustPoint + kWindGustOffset));
    vec3 drifted = (point - flow * time) / max(zone.turbulenceScale, kWindMinNoiseScale);
    vec3 wander = vec3(
        windNoise(state, drifted),
        windNoise(state, drifted + kWindTurbulenceY),
        windNoise(state, drifted + kWindTurbulenceZ)
    );

    return weight * (flow * (1.0 + zone.gustStrength * gust) + wander * (zone.turbulence * magnitude));
}

// Ветер сцены в точке position (мир) в момент time, м/с: сумма зон.
vec3 windVelocityAt(vec3 position, float time)
{
    vec3 velocity = vec3(0.0);
    for (int i = 0; i < frame.windZoneCount; ++i) {
        velocity += windZoneVelocity(frame.windZones[i], position, time);
    }

    return velocity;
}

// Ветер сцены в точке position сейчас.
vec3 windVelocity(vec3 position)
{
    return windVelocityAt(position, frame.time);
}

// Точка растения worldPosition, согнутая ветром в момент time: root -
// корень растения (мир), flexibility - гибкость (0 - стоит, 1 - трава,
// дерево - сотые). Растение клонится целиком по ветру у корня на угол по
// скорости ветра и колышется около него; низ стебля гнётся меньше верха,
// а точка опускается, чтобы длина стебля не менялась.
vec3 windBendAt(vec3 worldPosition, vec3 root, float flexibility, float time)
{
    float height = worldPosition.y - root.y;
    if (height <= 0.0 || flexibility <= 0.0 || frame.windZoneCount == 0) {
        return worldPosition;
    }
    vec2 wind = windVelocityAt(root, time).xz;
    float speed = length(wind);
    if (speed <= 0.0) {
        return worldPosition;
    }
    float phase = fract(sin(dot(root.xz, kWindPhaseHash)) * kWindPhaseScale) * kWindTwoPi;
    float flutter = 1.0 + kWindFlutterShare * sin(kWindTwoPi * kWindFlutterHertz * time + phase);
    float lean = min(flexibility * kWindLeanPerSpeed * speed * flutter, kWindMaxLean);
    float reach = height * height / (height + kWindBendBase);
    vec2 offset = wind / speed * (sin(lean) * reach);
    float drop = height - sqrt(max(height * height - dot(offset, offset), 0.0));

    return worldPosition + vec3(offset.x, -drop, offset.y);
}

vec3 windBend(vec3 worldPosition, vec3 root, float flexibility)
{
    return windBendAt(worldPosition, root, flexibility, frame.time);
}

#endif
