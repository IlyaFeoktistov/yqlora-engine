// Общее у проходов экранного GI (ssgi_trace.frag, ssgi_denoise.frag): блок
// настроек и точки вида по глубине кадра.

// Повторяет ScreenGiUniforms в ScreenGiPass.cpp.
layout(set = 2, binding = 4, std140) uniform ScreenGi {
    // Из NDC и глубины этого кадра (с дрожанием, как она нарисована) в мир и
    // из мира в NDC прошлого кадра.
    mat4 inverseViewProjection;
    mat4 viewProjection;
    mat4 previousViewProjection;
    vec3 cameraPosition;
    // Метры: дальше луч не идёт.
    float radius;
    vec2 depthSize;
    float intensity;
    // Доля прошлых кадров; 0 - их нет.
    float historyWeight;
    // Во сколько раз трасса меньше кадра по стороне.
    int scale;
    // Кадр вида: шум лучей свой в каждом.
    int frame;
} ssgi;

vec3 ssgiWorld(vec2 uv, float depth)
{
    vec4 point = ssgi.inverseViewProjection * vec4(uv * 2.0 - 1.0, depth, 1.0);

    return point.xyz / point.w;
}

bool ssgiSky(float depth)
{
    return depth >= 1.0;
}
