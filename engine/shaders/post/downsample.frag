#version 450

// Уменьшение вдвое фильтром из 13 отсчётов (Jimenez, "Next Generation Post
// Processing in Call of Duty: Advanced Warfare", 2014): пять перекрытых
// квадратов 4 x 4 текселя, средний весит половину. В отличие от простого
// среднего четырёх текселей маленькая яркая точка не мерцает, когда камера
// сдвигается на пиксель. Сумма весов - 1: ровный цвет остаётся тем же.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D source;

#ifdef YQLORA_BLOOM_THRESHOLD
// Первый уровень стилизованного свечения: что ниже порога, не светится.
// Повторяет ThresholdUniforms в BloomPass.cpp.
layout(set = 2, binding = 1, std140) uniform Threshold {
    float threshold;
    // Доля порога, за которую свечение нарастает (мягкое колено).
    float knee;
} bloom;

vec3 thresholded(vec3 color)
{
    float brightness = max(color.r, max(color.g, color.b));
    float knee = bloom.threshold * bloom.knee + 1e-5;
    float soft = clamp(brightness - bloom.threshold + knee, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee);
    float contribution = max(soft, brightness - bloom.threshold) / max(brightness, 1e-5);

    return color * contribution;
}
#endif

layout(location = 0) out vec4 fragColor;

vec3 tap(vec2 texel, float x, float y)
{
    return texture(source, vUv + texel * vec2(x, y)).rgb;
}

void main()
{
    vec2 texel = 1.0 / vec2(textureSize(source, 0));
    vec3 center = tap(texel, 0.0, 0.0);
    vec3 corners = tap(texel, -2.0, 2.0) + tap(texel, 2.0, 2.0) + tap(texel, -2.0, -2.0) + tap(texel, 2.0, -2.0);
    vec3 sides = tap(texel, 0.0, 2.0) + tap(texel, -2.0, 0.0) + tap(texel, 2.0, 0.0) + tap(texel, 0.0, -2.0);
    vec3 inner = tap(texel, -1.0, 1.0) + tap(texel, 1.0, 1.0) + tap(texel, -1.0, -1.0) + tap(texel, 1.0, -1.0);
    vec3 color = center * 0.125 + corners * 0.03125 + sides * 0.0625 + inner * 0.125;
#ifdef YQLORA_BLOOM_THRESHOLD
    color = thresholded(color);
#endif
    fragColor = vec4(color, 1.0);
}
