// Входы вершин по постоянным местам профиля шейдеров.
#ifndef YQLORA_VERTEX_GLSL
#define YQLORA_VERTEX_GLSL

#define YQLORA_POSITION_LOCATION 0
#define YQLORA_NORMAL_LOCATION 1
#define YQLORA_UV0_LOCATION 2
// vec4 как TANGENT в glTF: xyz - касательная, w - знак бинормали.
#define YQLORA_TANGENT_LOCATION 3
// Входы экземпляра частицы (particles.glsl).
#define YQLORA_PARTICLE_POSITION_SIZE_LOCATION 4
#define YQLORA_PARTICLE_COLOR_LOCATION 5
#define YQLORA_PARTICLE_VELOCITY_ROTATION_LOCATION 6
#define YQLORA_PARTICLE_FRAME_LIFE_LOCATION 7
// Второй поток вершин меша со скином: номера четырёх костей (числами) и веса.
#define YQLORA_JOINTS_LOCATION 8
#define YQLORA_WEIGHTS_LOCATION 9
// Вход экземпляра ландшафта (terrain.glsl): четверть узла.
#define YQLORA_TERRAIN_QUADRANT_LOCATION 10
// Входы экземпляра меша (YQLORA_INSTANCED): строки аффинной матрицы в осях
// владельца и оттенок.
#define YQLORA_INSTANCE_ROW0_LOCATION 11
#define YQLORA_INSTANCE_ROW1_LOCATION 12
#define YQLORA_INSTANCE_ROW2_LOCATION 13
#define YQLORA_INSTANCE_TINT_LOCATION 14

#endif
