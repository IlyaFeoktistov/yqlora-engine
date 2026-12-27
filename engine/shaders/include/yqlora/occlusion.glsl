// Тексель затенения окружением вида (AmbientOcclusionPass): r - видимость
// неба 0..1, gb - изогнутая нормаль в мире (среднее направление, куда
// поверхность видит небо) в октаэдрической раскладке, a - расстояние до
// камеры той поверхности, для которой они посчитаны; 0 - затенения здесь
// нет (небо, вид без него).
#ifndef YQLORA_OCCLUSION_GLSL
#define YQLORA_OCCLUSION_GLSL

// Единичный вектор в две координаты -1..1 (октаэдр, развёрнутый в квадрат).
vec2 octahedralEncode(vec3 direction)
{
    vec3 folded = direction / (abs(direction.x) + abs(direction.y) + abs(direction.z));
    vec2 encoded = folded.xy;
    if (folded.z < 0.0) {
        vec2 signs = vec2(folded.x >= 0.0 ? 1.0 : -1.0, folded.y >= 0.0 ? 1.0 : -1.0);
        encoded = (1.0 - abs(folded.yx)) * signs;
    }

    return encoded;
}

vec3 octahedralDecode(vec2 encoded)
{
    vec3 direction = vec3(encoded, 1.0 - abs(encoded.x) - abs(encoded.y));
    float fold = max(-direction.z, 0.0);
    direction.x += direction.x >= 0.0 ? -fold : fold;
    direction.y += direction.y >= 0.0 ? -fold : fold;

    return normalize(direction);
}

vec4 packOcclusion(float visibility, vec3 bentNormal, float distanceToCamera)
{
    return vec4(visibility, octahedralEncode(bentNormal), distanceToCamera);
}

// Затенения нет: так помечен пиксель неба и вся текстура вида без него.
const vec4 YQLORA_NO_OCCLUSION = vec4(1.0, 0.0, 0.0, 0.0);

// Поверхность на расстоянии distanceToCamera - та, для которой посчитан
// тексель: прозрачное и частицы, нарисованные перед ней, затенения не берут.
const float YQLORA_OCCLUSION_DISTANCE_TOLERANCE = 0.01;

bool occlusionMatches(vec4 texel, float distanceToCamera)
{
    return texel.a > 0.0 && abs(texel.a - distanceToCamera) <= YQLORA_OCCLUSION_DISTANCE_TOLERANCE * distanceToCamera;
}

#endif
