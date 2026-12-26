// Общее для проходов глубины резкости (DofPass): кружок нерезкости точки по
// её расстоянию от камеры, как у настоящей линзы.
#ifndef YQLORA_DOF_GLSL
#define YQLORA_DOF_GLSL

// Повторяет DofUniforms в DofPass.cpp.
layout(set = 2, binding = 4, std140) uniform Dof {
    // Из NDC и глубины в пространство камеры: расстояние точки до неё.
    mat4 inverseProjection;
    // Метры.
    float focusDistance;
    // Радиус кружка нерезкости в пикселях этого прохода при (S2 - S1) / S2 = 1.
    float cocScale;
    // Предел радиуса в пикселях этого прохода.
    float maxRadius;
    // Лепестков диафрагмы; меньше 3 - круг.
    int blades;
    int nearBlur;
    int farBlur;
    // Шаг радиуса выборок размытия: столько их помещается до maxRadius.
    float radiusScale;
} dof;

// Расстояние до камеры вдоль её оси, метры, по глубине depth в точке uv.
float viewDistance(vec2 uv, float depth)
{
    vec4 point = dof.inverseProjection * vec4(uv * 2.0 - 1.0, depth, 1.0);

    return -point.z / point.w;
}

// Радиус кружка нерезкости в пикселях со знаком: меньше 0 - ближе фокуса,
// больше - дальше. Для линзы: c = f^2 / (N (S1 - f)) * (S2 - S1) / S2.
float circleOfConfusion(float distance)
{
    float coc = dof.cocScale * (distance - dof.focusDistance) / max(distance, 1e-4);
    if (coc < 0.0 && dof.nearBlur == 0 || coc > 0.0 && dof.farBlur == 0) {
        return 0.0;
    }

    return clamp(coc, -dof.maxRadius, dof.maxRadius);
}

#endif
