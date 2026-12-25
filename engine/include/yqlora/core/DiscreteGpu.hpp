#pragma once

// Просьба к драйверу отдать программу дискретной видеокарте на ноутбуках с
// двумя картами (встроенная и NVIDIA или AMD). Windows смотрит на эти
// переменные только в исполняемом файле, не в dll, поэтому макрос ставят
// в main программы: редактора и проигрывателя игры. На других системах
// карту выбирает platform::initialize.
#if defined(_WIN32)
#define YQLORA_PREFER_DISCRETE_GPU()                                                                                   \
    extern "C" {                                                                                                       \
    __declspec(dllexport) unsigned long NvOptimusEnablement = 1;                                                       \
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;                                                \
    }
#else
#define YQLORA_PREFER_DISCRETE_GPU()
#endif
