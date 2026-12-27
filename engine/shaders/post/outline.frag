#version 450

// Контур предметов по HDR-кадру до сглаживания. Край: сосед дальше и не
// лежит в плоскости этой точки (плоская стена под любым углом линий не
// даёт). Ребро: нормали этой точки и соседа расходятся больше порога.
// Линия ложится на ближнюю поверхность, ребро - на одну сторону, поэтому
// толщина везде одна.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D source;
layout(set = 2, binding = 1) uniform sampler2D depthMap;

// Повторяет OutlineUniforms в OutlineEffectPass.cpp.
layout(set = 2, binding = 2, std140) uniform Outline {
    // Из NDC и глубины кадра (с дрожанием TAA, как она нарисована) в вид.
    mat4 inverseProjection;
    // Линейный.
    vec3 color;
    float intensity;
    // Расстояние соседа от плоскости точки в долях расстояния до камеры.
    float depthThreshold;
    // Косинус угла между нормалями, ниже которого изгиб - ребро.
    float normalCosine;
    float fadeStart;
    float fadeEnd;
    int width;
} outline;

layout(location = 0) out vec4 fragColor;

// Плавный переход от порога до такой его доли сверху: край без лесенки
// на границе порога.
const float kThresholdSoftness = 1.5;
// Ширина плавного перехода ребра по косинусу.
const float kCreaseSoftness = 0.05;

// Глубина 1 - дальняя плоскость: там ничего не нарисовано.
bool isSky(float depth)
{
    return depth >= 1.0;
}

float depthAt(ivec2 pixel)
{
    return texelFetch(depthMap, clamp(pixel, ivec2(0), textureSize(depthMap, 0) - 1), 0).r;
}

vec3 viewPosition(ivec2 pixel, float depth)
{
    vec2 uv = (vec2(pixel) + 0.5) / vec2(textureSize(depthMap, 0));
    vec4 point = outline.inverseProjection * vec4(uv * 2.0 - 1.0, depth, 1.0);

    return point.xyz / point.w;
}

vec3 viewAt(ivec2 pixel)
{
    return viewPosition(pixel, depthAt(pixel));
}

// Нормаль по глубине: с каждой стороны берётся сосед ближе по глубине,
// чтобы на краю предмета не брать фон.
vec3 normalAt(ivec2 pixel, vec3 center)
{
    vec3 left = viewAt(pixel - ivec2(1, 0));
    vec3 right = viewAt(pixel + ivec2(1, 0));
    vec3 down = viewAt(pixel - ivec2(0, 1));
    vec3 up = viewAt(pixel + ivec2(0, 1));
    vec3 dx = abs(right.z - center.z) < abs(center.z - left.z) ? right - center : center - left;
    vec3 dy = abs(up.z - center.z) < abs(center.z - down.z) ? up - center : center - down;

    return normalize(cross(dx, dy));
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec4 scene = texelFetch(source, pixel, 0);
    float depth = depthAt(pixel);
    if (isSky(depth)) {
        fragColor = scene;
        return;
    }
    vec3 center = viewPosition(pixel, depth);
    float distanceToCamera = length(center);
    vec3 normal = normalAt(pixel, center);
    const ivec2 kDirections[4] = ivec2[4](ivec2(1, 0), ivec2(0, 1), ivec2(-1, 0), ivec2(0, -1));
    float edge = 0.0;
    for (int i = 0; i < 4; ++i) {
        ivec2 neighbor = pixel + kDirections[i] * outline.width;
        float neighborDepth = depthAt(neighbor);
        if (isSky(neighborDepth)) {
            edge = 1.0;
            break;
        }
        vec3 position = viewPosition(neighbor, neighborDepth);
        float offset = abs(dot(position - center, normal)) / distanceToCamera;
        if (position.z < center.z) {
            edge = max(edge, smoothstep(outline.depthThreshold, outline.depthThreshold * kThresholdSoftness, offset));
        }
        // Ребро - только к соседям справа и сверху, на одну сторону, и
        // только на той же поверхности: за краем нормаль фона - не ребро.
        if (i < 2 && offset < outline.depthThreshold) {
            float cosine = dot(normal, normalAt(neighbor, position));
            edge = max(edge, 1.0 - smoothstep(outline.normalCosine - kCreaseSoftness, outline.normalCosine, cosine));
        }
    }
    float fade = 1.0 - smoothstep(outline.fadeStart, outline.fadeEnd, distanceToCamera);
    fragColor = vec4(mix(scene.rgb, outline.color, edge * fade * outline.intensity), scene.a);
}
