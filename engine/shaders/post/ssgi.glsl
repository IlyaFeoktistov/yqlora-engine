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
    // Место камеры в прошлом кадре: с ним сверяется расстояние прошлого кадра.
    vec3 previousCameraPosition;
    float intensity;
    vec2 depthSize;
    // Доля прошлых кадров; 0 - их нет.
    float historyWeight;
    // Во сколько раз трасса меньше кадра по стороне.
    int scale;
    // Кадр вида: шум лучей свой в каждом.
    int frame;
} ssgi;

// Две точки - одна поверхность, если их расстояния до камеры отличаются не
// больше этой доли.
const float kSameSurface = 0.05;

bool ssgiSameSurface(float a, float b)
{
    return abs(a - b) <= kSameSurface * b;
}

// Точка world видна в прошлом кадре в previousUv: расстояние до прошлой
// камеры, записанное тогда (previousDistance), то же. Иначе там было другое
// (персонаж, который ушёл, открыл стену) и брать прошлое нельзя.
bool ssgiSeenBefore(sampler2D previousDistance, vec3 world, vec2 previousUv)
{
    float before = texture(previousDistance, previousUv).r;

    return before > 0.0 && ssgiSameSurface(before, length(world - ssgi.previousCameraPosition));
}

vec3 ssgiWorld(vec2 uv, float depth)
{
    vec4 point = ssgi.inverseViewProjection * vec4(uv * 2.0 - 1.0, depth, 1.0);

    return point.xyz / point.w;
}

bool ssgiSky(float depth)
{
    return depth >= 1.0;
}
