#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"

#include <cstdint>

namespace yqlora {

// Генератор PCG32 (O'Neill, XSH RR): одно зерно даёт одну и ту же
// последовательность на любой платформе и любом компиляторе, поэтому
// частицы с заданным зерном одинаковы в каждом запуске. Распределения
// стандартной библиотеки этого не обещают, поэтому числа из битов - свои.
class YQLORA_API Random {
public:
    explicit Random(std::uint64_t seed = 0);

    std::uint32_t next();

    // [0, 1).
    float unit();

    // [min, max).
    float range(float min, float max);

    // Равномерно на сфере радиуса 1.
    Vec3 onUnitSphere();

    // Равномерно в круге радиуса 1 в плоскости XY.
    Vec2 insideUnitCircle();

private:
    std::uint64_t m_state = 0;
};

// Число [0, 1) из пары чисел без состояния: своё случайное значение у
// каждой частицы (seed) для каждого модуля (salt), одно и то же за всю её
// жизнь.
YQLORA_API float hashUnit(std::uint32_t seed, std::uint32_t salt);

} // namespace yqlora
