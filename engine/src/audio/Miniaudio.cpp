// Реализация miniaudio (библиотека из одного заголовка) собирается здесь, один раз.
// Кодирование в файлы движку не нужно. Ogg Vorbis miniaudio читает через
// stb_vorbis: его объявления - до реализации miniaudio (по ним она включает
// декодер Vorbis), а реализация - после, как велит документация miniaudio.
#define MA_NO_ENCODING
#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
#undef STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>
