#version 450

// FXAA (Timothy Lottes, вариант Quality): по перепаду яркости находит
// край, идёт вдоль него до концов и сдвигает чтение пикселя поперёк края
// на долю, которая выходит по положению пикселя на нём. Работает по
// картинке после тональной компрессии, в sRGB, где перепад - как его
// видит глаз.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D source;

layout(location = 0) out vec4 fragColor;

// Край - перепад больше этой доли самой яркой точки соседей...
const float kEdgeThreshold = 0.125;
// ...и не меньше этого: в темноте шум не сглаживается.
const float kEdgeThresholdMin = 0.0312;
// Насколько сглаживаются детали меньше пикселя.
const float kSubpixel = 0.75;
const int kSteps = 12;
const float kStepSizes[kSteps] = float[](1.0, 1.0, 1.0, 1.0, 1.0, 1.5, 2.0, 2.0, 2.0, 2.0, 4.0, 8.0);

float luma(vec3 color)
{
    return dot(color, vec3(0.299, 0.587, 0.114));
}

float lumaAt(vec2 uv)
{
    return luma(texture(source, uv).rgb);
}

void main()
{
    vec2 texel = 1.0 / vec2(textureSize(source, 0));
    vec2 uv = vUv;
    vec4 center = texture(source, uv);
    float lumaM = luma(center.rgb);
    float lumaS = lumaAt(uv + vec2(0.0, -texel.y));
    float lumaN = lumaAt(uv + vec2(0.0, texel.y));
    float lumaW = lumaAt(uv + vec2(-texel.x, 0.0));
    float lumaE = lumaAt(uv + vec2(texel.x, 0.0));
    float rangeMax = max(lumaM, max(max(lumaN, lumaS), max(lumaW, lumaE)));
    float rangeMin = min(lumaM, min(min(lumaN, lumaS), min(lumaW, lumaE)));
    float range = rangeMax - rangeMin;
    if (range < max(kEdgeThresholdMin, rangeMax * kEdgeThreshold)) {
        fragColor = center;
        return;
    }

    float lumaSW = lumaAt(uv + vec2(-texel.x, -texel.y));
    float lumaNE = lumaAt(uv + vec2(texel.x, texel.y));
    float lumaNW = lumaAt(uv + vec2(-texel.x, texel.y));
    float lumaSE = lumaAt(uv + vec2(texel.x, -texel.y));
    float lumaSN = lumaS + lumaN;
    float lumaWE = lumaW + lumaE;
    float westCorners = lumaSW + lumaNW;
    float eastCorners = lumaSE + lumaNE;
    float northCorners = lumaNE + lumaNW;
    float southCorners = lumaSE + lumaSW;
    float edgeHorizontal = abs(-2.0 * lumaW + westCorners) + abs(-2.0 * lumaM + lumaSN) * 2.0
                           + abs(-2.0 * lumaE + eastCorners);
    float edgeVertical = abs(-2.0 * lumaN + northCorners) + abs(-2.0 * lumaM + lumaWE) * 2.0
                         + abs(-2.0 * lumaS + southCorners);
    bool horizontal = edgeHorizontal >= edgeVertical;

    // Сторона края, где перепад круче.
    float luma1 = horizontal ? lumaS : lumaW;
    float luma2 = horizontal ? lumaN : lumaE;
    float gradient1 = luma1 - lumaM;
    float gradient2 = luma2 - lumaM;
    bool steepest1 = abs(gradient1) >= abs(gradient2);
    float gradientScaled = 0.25 * max(abs(gradient1), abs(gradient2));
    float stepLength = horizontal ? texel.y : texel.x;
    float localAverage = 0.5 * (luma2 + lumaM);
    if (steepest1) {
        stepLength = -stepLength;
        localAverage = 0.5 * (luma1 + lumaM);
    }

    // По краю в обе стороны до его концов.
    vec2 onEdge = uv + (horizontal ? vec2(0.0, stepLength * 0.5) : vec2(stepLength * 0.5, 0.0));
    vec2 along = horizontal ? vec2(texel.x, 0.0) : vec2(0.0, texel.y);
    vec2 uv1 = onEdge - along * kStepSizes[0];
    vec2 uv2 = onEdge + along * kStepSizes[0];
    float end1 = lumaAt(uv1) - localAverage;
    float end2 = lumaAt(uv2) - localAverage;
    bool reached1 = abs(end1) >= gradientScaled;
    bool reached2 = abs(end2) >= gradientScaled;
    for (int i = 1; i < kSteps && !(reached1 && reached2); ++i) {
        if (!reached1) {
            uv1 -= along * kStepSizes[i];
            end1 = lumaAt(uv1) - localAverage;
            reached1 = abs(end1) >= gradientScaled;
        }
        if (!reached2) {
            uv2 += along * kStepSizes[i];
            end2 = lumaAt(uv2) - localAverage;
            reached2 = abs(end2) >= gradientScaled;
        }
    }
    float distance1 = horizontal ? uv.x - uv1.x : uv.y - uv1.y;
    float distance2 = horizontal ? uv2.x - uv.x : uv2.y - uv.y;
    bool towards1 = distance1 < distance2;
    float nearest = min(distance1, distance2);
    float offset = 0.5 - nearest / (distance1 + distance2);
    // Сдвиг только если у ближнего конца перепад того же знака, что в центре.
    bool centerDarker = lumaM < localAverage;
    bool correct = ((towards1 ? end1 : end2) < 0.0) != centerDarker;
    float edgeOffset = correct ? offset : 0.0;

    // Детали меньше пикселя: по отличию от среднего соседей.
    float average = (2.0 * (lumaSN + lumaWE) + westCorners + eastCorners) / 12.0;
    float subpixel = clamp(abs(average - lumaM) / range, 0.0, 1.0);
    subpixel = (-2.0 * subpixel + 3.0) * subpixel * subpixel;
    float finalOffset = max(edgeOffset, subpixel * subpixel * kSubpixel);

    vec2 finalUv = uv + (horizontal ? vec2(0.0, finalOffset * stepLength) : vec2(finalOffset * stepLength, 0.0));
    fragColor = vec4(texture(source, finalUv).rgb, center.a);
}
