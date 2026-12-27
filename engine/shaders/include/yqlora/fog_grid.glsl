// Сетка объёмного тумана вдоль вида: срезы по глубине вида, гуще у камеры
// (глубина растёт как квадрат номера среза). Одна раскладка у проходов
// тумана (VolumetricFogPass) и у тех, кто туман берёт (fog.glsl).
#ifndef YQLORA_FOG_GRID_GLSL
#define YQLORA_FOG_GRID_GLSL

// Глубина вида (метры по оси камеры) на месте среза slice (0..slices).
float fogSliceDepth(float slice, float distance, float slices)
{
    float share = slice / slices;

    return distance * share * share;
}

// Место глубины вида depth в сетке, в срезах (0..slices).
float fogSliceOf(float depth, float distance, float slices)
{
    return sqrt(max(depth, 0.0) / distance) * slices;
}

#endif
