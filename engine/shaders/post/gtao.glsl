// Общее у проходов затенения окружением (gtao.frag, gtao_denoise.frag):
// блок настроек и точки вида по глубине кадра.
#include <yqlora/occlusion.glsl>

// Повторяет GtaoUniforms в AmbientOcclusionPass.cpp.
layout(set = 2, binding = 2, std140) uniform Gtao {
    // Из NDC и глубины кадра (с дрожанием TAA, как она нарисована) в вид.
    mat4 inverseProjection;
    // Из вида в мир: изогнутая нормаль хранится мировой.
    mat4 viewToWorld;
    // Размер глубины кадра, пиксели.
    vec2 depthSize;
    float radius;
    // Вес соседа по расстоянию d: saturate(d * falloffScale + falloffBias).
    float falloffScale;
    float falloffBias;
    // Пикселей в метре на расстоянии 1 м по оси камеры.
    float pixelsPerMetre;
    float intensity;
    // Номер кадра в круге дрожания TAA: шум меняется, и TAA его усредняет;
    // без TAA всегда 0.
    float noisePhase;
    int directions;
    int steps;
    // Во сколько раз сырое затенение меньше кадра по стороне: 1 или 2.
    int scale;
} gtao;

// Точка вида в середине пикселя pixel глубины кадра.
vec3 viewPosition(ivec2 pixel, float depth)
{
    vec2 uv = (vec2(pixel) + 0.5) / gtao.depthSize;
    vec4 point = gtao.inverseProjection * vec4(uv * 2.0 - 1.0, depth, 1.0);

    return point.xyz / point.w;
}

// Глубина 1 - дальняя плоскость: там ничего не нарисовано.
bool isSky(float depth)
{
    return depth >= 1.0;
}
