#version 450

// Проба GI (GiPass): шесть граней куба вокруг неё сняты рядом в одной
// текстуре (цвет и глубина). Плитка освещённости: каждый тексель - сумма
// света по направлениям сферы с весом косинуса к его направлению; плитка
// расстояний: средняя даль до стен и её квадрат вокруг его направления.
// Направления - точки Фибоначчи на сфере; где ничего не снято - небо (куб
// света неба).
#include <yqlora/exposure.glsl>
#include <yqlora/occlusion.glsl>
#include <yqlora/uniforms.glsl>

layout(set = 2, binding = 0) uniform sampler2D captureColor;
layout(set = 2, binding = 1) uniform sampler2D captureDepth;
layout(set = 2, binding = 2) uniform samplerCube skyRadiance;

// Повторяет GiIntegrateUniforms в GiPass.cpp.
layout(set = 2, binding = 3, std140) uniform GiIntegrate {
    mat4 faceViewProjection[6];
    mat4 inverseFaceViewProjection[6];
    vec3 probe;
    // Дальше этого (метры) расстояния не копятся: так их квадрат влезает в
    // половинный float.
    float maxDistance;
    // Угол плитки в атласе, пиксели.
    ivec2 tileCorner;
    int tileSize;
    // 0 - освещённость, 1 - расстояния.
    int distances;
    // Сторона грани захвата, пиксели.
    int faceSize;
    int samples;
} integrate;

layout(location = 0) out vec4 fragColor;

const float kGoldenAngle = 2.39996323;
// Резкость веса расстояний вокруг направления текселя: как в DDGI.
const float kDistanceSharpness = 50.0;

vec3 fibonacciDirection(int index, int count)
{
    float y = 1.0 - (float(index) + 0.5) / float(count) * 2.0;
    float radius = sqrt(max(1.0 - y * y, 0.0));
    float angle = kGoldenAngle * float(index);

    return vec3(cos(angle) * radius, y, sin(angle) * radius);
}

// Грань куба направления: по наибольшей оси, в порядке +X, -X, +Y, -Y, +Z, -Z.
int cubeFaceOf(vec3 direction)
{
    vec3 axis = abs(direction);
    if (axis.x >= axis.y && axis.x >= axis.z) {
        return direction.x > 0.0 ? 0 : 1;
    }
    if (axis.y >= axis.z) {
        return direction.y > 0.0 ? 2 : 3;
    }

    return direction.z > 0.0 ? 4 : 5;
}

void main()
{
    vec2 local = (gl_FragCoord.xy - vec2(integrate.tileCorner)) / float(integrate.tileSize);
    vec3 direction = octahedralDecode(local * 2.0 - 1.0);
    vec3 sum = vec3(0.0);
    float weights = 0.0;
    for (int i = 0; i < integrate.samples; ++i) {
        vec3 sampleDirection = fibonacciDirection(i, integrate.samples);
        float cosine = dot(direction, sampleDirection);
        if (cosine <= 0.0) {
            continue;
        }
        int face = cubeFaceOf(sampleDirection);
        vec4 clip = integrate.faceViewProjection[face] * vec4(integrate.probe + sampleDirection, 1.0);
        vec2 uv = clamp(clip.xy / clip.w * 0.5 + 0.5, 0.0, 1.0);
        ivec2 texel = ivec2(min(uv * float(integrate.faceSize), vec2(integrate.faceSize - 1)));
        texel.x += face * integrate.faceSize;
        float depth = texelFetch(captureDepth, texel, 0).r;
        bool sky = depth >= 1.0;
        if (integrate.distances != 0) {
            float distanceToWall = integrate.maxDistance;
            if (!sky) {
                vec4 point = integrate.inverseFaceViewProjection[face] * vec4(uv * 2.0 - 1.0, depth, 1.0);
                distanceToWall = min(length(point.xyz / point.w - integrate.probe), integrate.maxDistance);
            }
            float weight = pow(cosine, kDistanceSharpness);
            sum += vec3(distanceToWall, distanceToWall * distanceToWall, 0.0) * weight;
            weights += weight;
        } else {
            vec3 radiance = sky ? textureLod(skyRadiance, sampleDirection, 0.0).rgb * frame.ambientIntensity
                                : texelFetch(captureColor, texel, 0).rgb;
            // Захват в нитах у неба с солнцем доходит до предела половинного
            // float: бесконечность и NaN одной пробы через многократное
            // отражение заразили бы все, а через свечение - весь кадр.
            radiance = any(isnan(radiance)) ? vec3(0.0) : min(radiance, vec3(YQLORA_MAX_EXPOSED));
            sum += radiance * cosine;
        }
    }
    if (integrate.distances != 0) {
        fragColor = vec4(weights > 0.0 ? sum / weights : vec3(integrate.maxDistance, integrate.maxDistance * integrate.maxDistance, 0.0), 1.0);
        return;
    }
    // E / pi по сфере из N равных долей 4 pi / N: (4 / N) * сумма L cos.
    // Альфа 1 - проба снята.
    fragColor = vec4(sum * 4.0 / float(integrate.samples), 1.0);
}
