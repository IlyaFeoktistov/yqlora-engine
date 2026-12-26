#version 450

// Глубина резкости, шаг 2: размытие кружком нерезкости сбором (Dennis
// Gustafsson, "Bokeh depth of field in a single pass", 2018). Выборки по
// спирали золотого угла с растущим радиусом; выборка добавляет свой цвет,
// если её кружок дотягивается до этой точки. Задний план не размазывается
// поверх резкого переднего: его кружок ограничен двумя кружками середины.
// Форма боке - многоугольник диафрагмы. В альфе выхода - кружок с учётом
// размытого переднего плана, который заходит на эту точку.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D source;

#include "dof.glsl"

layout(location = 0) out vec4 fragColor;

const float kGoldenAngle = 2.39996323;
const float kPi = 3.14159265;

// Радиус многоугольника диафрагмы в направлении angle относительно
// вписанного в него круга радиуса 1 у вершин.
float apertureShape(float angle)
{
    if (dof.blades < 3) {
        return 1.0;
    }
    float sector = 2.0 * kPi / float(dof.blades);
    float local = mod(angle, sector) - 0.5 * sector;

    return cos(0.5 * sector) / cos(local);
}

void main()
{
    vec2 texel = 1.0 / vec2(textureSize(source, 0));
    vec4 center = texture(source, vUv);
    float centerSize = abs(center.a);
    vec3 color = center.rgb;
    float total = 1.0;
    float nearSpread = max(-center.a, 0.0);
    float radius = dof.radiusScale;
    for (float angle = 0.0; radius < dof.maxRadius; angle += kGoldenAngle) {
        vec4 sampled = texture(source, vUv + vec2(cos(angle), sin(angle)) * radius * texel);
        float sampleSize = abs(sampled.a);
        if (sampled.a > center.a) {
            sampleSize = clamp(sampleSize, 0.0, centerSize * 2.0);
        }
        float reach = smoothstep(radius - 0.5, radius + 0.5, sampleSize * apertureShape(angle));
        color += mix(color / total, sampled.rgb, reach);
        total += 1.0;
        if (sampled.a < 0.0) {
            nearSpread = max(nearSpread, -sampled.a * reach);
        }
        radius += dof.radiusScale / radius;
    }
    float coc = nearSpread > centerSize ? -nearSpread : center.a;
    fragColor = vec4(color / total, coc);
}
