#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace yqlora {

// Живые частицы эмиттера: массив на каждое поле, частица i - элемент i
// каждого массива (без объекта на частицу: шаги модулей идут по одному
// полю подряд). Положения и скорости - в пространстве эффекта
// (ParticleSpace): в мире или в осях узла. Порядок частиц не постоянный:
// умершую заменяет последняя.
struct YQLORA_API ParticleBuffer {
    std::vector<Vec3> positions;
    std::vector<Vec3> velocities;
    // Секунды с рождения и сколько всего живёт.
    std::vector<float> ages;
    std::vector<float> lifetimes;
    std::vector<float> startSizes;
    std::vector<float> sizes;
    // Поворот в плоскости экрана, радианы.
    std::vector<float> rotations;
    // Линейный RGB и непрозрачность.
    std::vector<Vec4> startColors;
    std::vector<Vec4> colors;
    // Номер кадра текстуры (SpriteSheet), 0 - первый.
    std::vector<float> frames;
    // Своё случайное число частицы: значения Range за время жизни.
    std::vector<std::uint32_t> seeds;

    std::size_t size() const
    {
        return positions.size();
    }

    bool empty() const
    {
        return positions.empty();
    }

    // Добавляет count частиц со значениями по умолчанию в конец.
    void grow(std::size_t count);

    // Убирает частицу index: на её место встаёт последняя.
    void remove(std::size_t index);

    void clear();

    // Доля прожитого частицей index, 0..1.
    float lifeFraction(std::size_t index) const;
};

} // namespace yqlora
