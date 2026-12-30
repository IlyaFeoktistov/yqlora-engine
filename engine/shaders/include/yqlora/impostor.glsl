// Импостер (ImpostorData): кадры по октаэдру направлений, их выбор и
// пересчёт точки в кадр. Повторяет ImpostorData.cpp: запечённый атлас и
// его чтение должны совпадать до пикселя.
#ifndef YQLORA_IMPOSTOR_GLSL
#define YQLORA_IMPOSTOR_GLSL

// Взгляд ближе к оси Y, чем на такую долю, берёт "вверх" кадра по -Z.
const float YQLORA_IMPOSTOR_POLE = 0.999;

float impostorSign(float value)
{
    return value >= 0.0 ? 1.0 : -1.0;
}

// Направление на зрителя для точки uv 0..1 квадрата октаэдра.
vec3 impostorDirection(vec2 uv, bool hemisphere)
{
    vec2 p = uv * 2.0 - 1.0;
    if (hemisphere) {
        float x = (p.x + p.y) * 0.5;
        float z = (p.x - p.y) * 0.5;

        return normalize(vec3(x, 1.0 - abs(x) - abs(z), z));
    }
    vec2 xz = p;
    float y = 1.0 - abs(p.x) - abs(p.y);
    if (y < 0.0) {
        xz = vec2((1.0 - abs(p.y)) * impostorSign(p.x), (1.0 - abs(p.x)) * impostorSign(p.y));
    }

    return normalize(vec3(xz.x, y, xz.y));
}

// Обратное к impostorDirection.
vec2 impostorUv(vec3 direction, bool hemisphere)
{
    vec3 d = direction;
    if (hemisphere) {
        d.y = max(d.y, 0.0);
    }
    d /= abs(d.x) + abs(d.y) + abs(d.z);
    if (hemisphere) {
        return vec2(d.x + d.z, d.x - d.z) * 0.5 + 0.5;
    }
    vec2 xz = d.xz;
    if (d.y < 0.0) {
        xz = vec2((1.0 - abs(d.z)) * impostorSign(d.x), (1.0 - abs(d.x)) * impostorSign(d.z));
    }

    return xz * 0.5 + 0.5;
}

// Оси кадра: столбцы - вправо, вверх, на зрителя.
mat3 impostorFrameBasis(vec3 direction)
{
    vec3 up = abs(direction.y) < YQLORA_IMPOSTOR_POLE ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, -1.0);
    vec3 right = normalize(cross(up, direction));

    return mat3(right, cross(direction, right), direction);
}

// Направление кадра frame сетки frames x frames.
vec3 impostorFrameDirection(vec2 frame, float frames, bool hemisphere)
{
    return impostorDirection(frame / max(frames - 1.0, 1.0), hemisphere);
}

// Три кадра вокруг направления на зрителя и их веса: ячейка сетки делится
// диагональю на два треугольника, и точка смешивает три угла своего.
// xy и zw кадров первых двух, третий - в third; веса - в weights.
void impostorPickFrames(vec3 toViewer, float frames, bool hemisphere, out vec4 firstTwo, out vec2 third, out vec3 weights)
{
    float last = max(frames - 1.0, 1.0);
    vec2 grid = clamp(impostorUv(toViewer, hemisphere), 0.0, 1.0) * last;
    vec2 cell = min(floor(grid), vec2(last - 1.0));
    vec2 f = grid - cell;
    if (f.x + f.y < 1.0) {
        firstTwo = vec4(cell, cell + vec2(1.0, 0.0));
        third = cell + vec2(0.0, 1.0);
        weights = vec3(1.0 - f.x - f.y, f.x, f.y);
    } else {
        firstTwo = vec4(cell + vec2(1.0), cell + vec2(0.0, 1.0));
        third = cell + vec2(1.0, 0.0);
        weights = vec3(f.x + f.y - 1.0, 1.0 - f.x, 1.0 - f.y);
    }
}

#endif
