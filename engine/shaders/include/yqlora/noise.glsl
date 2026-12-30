// Шумы FastNoiseLite: те же алгоритмы, что у Noise в C++, поэтому одни
// настройки дают одни значения (с точностью float). Имена и документация -
// библиотеки: fnlCreateState, fnlGetNoise2D, fnlGetNoise3D, fnlDomainWarp3D.
// В отличие от Noise, значения не ограничены [-1, 1]: фракталы Ridged и
// PingPong выходят за край на ошибку округления.
#ifndef YQLORA_NOISE_GLSL
#define YQLORA_NOISE_GLSL

#include <yqlora/FastNoiseLite.glsl>

#endif
