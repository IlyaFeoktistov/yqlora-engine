#version 450

// Вид картинки после тональной компрессии, одним проходом: изгиб
// объектива, цветная кайма, виньетка, зерно. При силе 0 каждый эффект
// оставляет пиксель как был.
layout(location = 0) in vec2 vUv;

layout(set = 2, binding = 0) uniform sampler2D source;

// Повторяет LookUniforms в LookPass.cpp.
layout(set = 2, binding = 1, std140) uniform Look {
    // sRGB.
    vec3 vignetteColor;
    float vignetteIntensity;
    float vignetteSmoothness;
    float vignetteRoundness;
    float grainIntensity;
    float grainSize;
    float grainResponse;
    // Меняется каждый кадр: зерно своё в каждом.
    float grainSeed;
    float chromaticIntensity;
    float distortionIntensity;
    float distortionScale;
    // Ширина кадра к высоте.
    float aspect;
} look;

layout(location = 0) out vec4 fragColor;

// Сдвиг каймы у края кадра при силе 1, в долях расстояния до середины.
const float kMaxChromaticShift = 0.02;
// Множитель изгиба при силе 1.
const float kMaxDistortion = 1.0;
// Плавность виньетки 1 - такой показатель.
const float kVignettePower = 5.0;

float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
}

// Шум значений: сглаженные случайные числа в узлах сетки.
float valueNoise(vec2 p)
{
    vec2 cell = floor(p);
    vec2 f = fract(p);
    vec2 t = f * f * (3.0 - 2.0 * f);
    float a = hash(cell);
    float b = hash(cell + vec2(1.0, 0.0));
    float c = hash(cell + vec2(0.0, 1.0));
    float d = hash(cell + vec2(1.0, 1.0));

    return mix(mix(a, b, t.x), mix(c, d, t.x), t.y);
}

void main()
{
    vec2 uv = vUv;
    vec2 centered = uv - 0.5;
    vec2 aspectScale = vec2(look.aspect, 1.0);
    if (look.distortionIntensity != 0.0) {
        float r2 = dot(centered * aspectScale, centered * aspectScale);
        centered *= (1.0 + look.distortionIntensity * kMaxDistortion * r2) / look.distortionScale;
    } else {
        centered /= look.distortionScale;
    }
    uv = 0.5 + centered;

    vec3 color;
    if (look.chromaticIntensity > 0.0) {
        float shift = look.chromaticIntensity * kMaxChromaticShift;
        color.r = texture(source, 0.5 + centered * (1.0 - shift)).r;
        color.g = texture(source, uv).g;
        color.b = texture(source, 0.5 + centered * (1.0 + shift)).b;
    } else {
        color = texture(source, uv).rgb;
    }

    vec2 fromCenter = abs(vUv - 0.5) * look.vignetteIntensity * 2.0;
    fromCenter.x *= mix(1.0, look.aspect, look.vignetteRoundness);
    float lit = pow(clamp(1.0 - dot(fromCenter, fromCenter), 0.0, 1.0), look.vignetteSmoothness * kVignettePower);
    color = mix(look.vignetteColor, color, lit);

    if (look.grainIntensity > 0.0) {
        vec2 grid = gl_FragCoord.xy / look.grainSize + look.grainSeed * 1000.0;
        float noise = valueNoise(grid) + valueNoise(grid * 2.1 + 17.0) * 0.5 - 0.75;
        float luminance = dot(color, vec3(0.2126, 0.7152, 0.0722));
        float amount = look.grainIntensity * mix(1.0, 1.0 - luminance, look.grainResponse);
        color += noise * amount * 0.5;
    }
    fragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}
