#pragma once

#include <cstddef>
#include <vector>

namespace yqlora {

// Линия задержки моно с дробной задержкой, которая меняется на ходу: между
// отсчётами - линейно, так длина плавно тянется без щелчков (задержка до
// отзвука и эхо зоны, когда слушатель идёт между зонами). Память - заранее,
// в аудиопотоке не выделяется.
class AudioDelayLine {
public:
    AudioDelayLine() = default;

    // Самая длинная задержка - maxFrames отсчётов.
    explicit AudioDelayLine(std::size_t maxFrames);

    // Отсчёт delayFrames назад от следующего записываемого (0..maxFrames).
    float read(float delayFrames) const;

    void write(float sample);

    void clear();

private:
    std::vector<float> m_buffer;
    std::size_t m_head = 0;
};

} // namespace yqlora
