#version 450

// Шум облаков (CloudsPass), срез noise.slice объёмной текстуры размера
// noise.size. Повторяется по всем осям: ячейки шума берутся по модулю
// своего числа. Форма (noise.detail = 0): r - Perlin-Worley (Perlin,
// подтянутый к Worley: пушистые клубы), gba - Worley 4, 8 и 16 ячеек на
// сторону. Детали (noise.detail = 1): rgb - Worley 2, 4 и 8 ячеек (с
// октавами до 32).
layout(location = 0) out vec4 fragColor;

// Повторяет CloudNoiseUniforms в CloudsPass.cpp.
layout(set = 2, binding = 0, std140) uniform CloudNoise {
    int slice;
    int size;
    int detail;
} noise;

const int kShapeWorleyCells = 4;
const int kShapePerlinCells = 4;
const int kDetailWorleyCells = 2;
const int kPerlinOctaves = 5;

// Хеш целой точки (PCG 3D, Jarzynski и Olano 2020) в 0..1.
vec3 hash3(uvec3 v)
{
    v = v * 1664525u + 1013904223u;
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    v ^= v >> 16u;
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;

    return vec3(v) / float(0xffffffffu);
}

uvec3 wrapCell(ivec3 cell, int cells)
{
    return uvec3((cell % cells + cells) % cells);
}

// Worley: 1 - расстояние до ближайшей точки ячеек (в долях ячейки), cells
// ячеек на сторону; точка p в 0..1.
float worley(vec3 p, int cells)
{
    vec3 scaled = p * float(cells);
    ivec3 cell = ivec3(floor(scaled));
    vec3 inside = fract(scaled);
    float nearest = 1.0;
    for (int z = -1; z <= 1; ++z) {
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                ivec3 offset = ivec3(x, y, z);
                vec3 point = vec3(offset) + hash3(wrapCell(cell + offset, cells));
                nearest = min(nearest, length(point - inside));
            }
        }
    }

    return 1.0 - nearest;
}

// Три октавы Worley с весами, как читает clouds.glsl.
float worleyOctaves(vec3 p, int cells)
{
    return worley(p, cells) * 0.625 + worley(p, cells * 2) * 0.25 + worley(p, cells * 4) * 0.125;
}

// Градиентный шум Perlin с периодом cells ячеек, -1..1.
float perlin(vec3 p, int cells)
{
    vec3 scaled = p * float(cells);
    ivec3 cell = ivec3(floor(scaled));
    vec3 inside = fract(scaled);
    vec3 fade = inside * inside * inside * (inside * (inside * 6.0 - 15.0) + 10.0);
    float corners[8];
    for (int i = 0; i < 8; ++i) {
        ivec3 offset = ivec3(i & 1, (i >> 1) & 1, (i >> 2) & 1);
        vec3 gradient = normalize(hash3(wrapCell(cell + offset, cells)) * 2.0 - 1.0);
        corners[i] = dot(gradient, inside - vec3(offset));
    }
    float x00 = mix(corners[0], corners[1], fade.x);
    float x10 = mix(corners[2], corners[3], fade.x);
    float x01 = mix(corners[4], corners[5], fade.x);
    float x11 = mix(corners[6], corners[7], fade.x);

    return mix(mix(x00, x10, fade.y), mix(x01, x11, fade.y), fade.z);
}

// Октавы Perlin в 0..1.
float perlinOctaves(vec3 p, int cells)
{
    float sum = 0.0;
    float weight = 0.5;
    float total = 0.0;
    for (int i = 0; i < kPerlinOctaves; ++i) {
        sum += perlin(p, cells << i) * weight;
        total += weight;
        weight *= 0.5;
    }

    return clamp(sum / total * 0.5 + 0.5, 0.0, 1.0);
}

void main()
{
    vec3 p = vec3(gl_FragCoord.xy, float(noise.slice) + 0.5) / float(noise.size);
    if (noise.detail != 0) {
        fragColor = vec4(
            worleyOctaves(p, kDetailWorleyCells),
            worleyOctaves(p, kDetailWorleyCells * 2),
            worleyOctaves(p, kDetailWorleyCells * 4),
            1.0
        );
        return;
    }
    float cloudWorley = worleyOctaves(p, kShapeWorleyCells);
    float perlinValue = perlinOctaves(p, kShapePerlinCells);
    // Perlin-Worley: Perlin, у которого низ подтянут к Worley.
    float perlinWorley = clamp((perlinValue - (cloudWorley - 1.0)) / (1.0 - (cloudWorley - 1.0)), 0.0, 1.0);
    fragColor = vec4(
        perlinWorley,
        worleyOctaves(p, kShapeWorleyCells),
        worleyOctaves(p, kShapeWorleyCells * 2),
        worleyOctaves(p, kShapeWorleyCells * 4)
    );
}
