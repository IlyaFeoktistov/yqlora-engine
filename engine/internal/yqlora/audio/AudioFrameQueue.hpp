#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace yqlora {

// Очередь кадров для узла графа, который считает звук кадрами постоянной
// длины (Steam Audio), а получает кусками любой длины: вход по каналам
// копится, обработка забирает его кадрами, выход (каналы вперемешку)
// отдаётся с задержкой ровно в один кадр. Память выделяется заранее:
// в аудиопотоке её не выделяют.
class AudioFrameQueue {
public:
    // Самый длинный кусок, который может попросить устройство, с запасом.
    static constexpr std::size_t kReserveFrames = 16384;

    AudioFrameQueue() = default;

    AudioFrameQueue(std::uint32_t inputChannels, std::uint32_t outputChannels, std::uint32_t frameSize)
        : m_inputChannels(inputChannels)
        , m_outputChannels(outputChannels)
        , m_frameSize(frameSize)
        , m_input(inputChannels)
        // Кадр тишины наперёд: выход есть всегда, задержка - один кадр.
        , m_output(static_cast<std::size_t>(frameSize) * outputChannels, 0.0f)
    {
        for (auto& channel : m_input) {
            channel.reserve(kReserveFrames);
        }
        m_output.reserve(kReserveFrames * outputChannels);
    }

    std::uint32_t frameSize() const
    {
        return m_frameSize;
    }

    // Кусок входа: frames кадров, каналы вперемешку.
    void push(const float* interleaved, std::uint32_t frames)
    {
        for (std::uint32_t frame = 0; frame < frames; ++frame) {
            for (std::uint32_t channel = 0; channel < m_inputChannels; ++channel) {
                m_input[channel].push_back(interleaved[frame * m_inputChannels + channel]);
            }
        }
    }

    bool hasFrame() const
    {
        return !m_input.empty() && m_input[0].size() >= m_frameSize;
    }

    // Отсчёты канала channel очередного кадра.
    const float* input(std::uint32_t channel) const
    {
        return m_input[channel].data();
    }

    // Место под выход очередного кадра (каналы вперемешку); после записи -
    // finishFrame.
    float* appendOutput()
    {
        const std::size_t base = m_output.size();
        m_output.resize(base + static_cast<std::size_t>(m_frameSize) * m_outputChannels);

        return m_output.data() + base;
    }

    void finishFrame()
    {
        for (auto& channel : m_input) {
            channel.erase(channel.begin(), channel.begin() + m_frameSize);
        }
    }

    // frames кадров выхода в out (каналы вперемешку); чего нет - тишина.
    void pop(float* out, std::uint32_t frames)
    {
        const std::size_t wanted = static_cast<std::size_t>(frames) * m_outputChannels;
        const std::size_t available = std::min(wanted, m_output.size());
        std::copy_n(m_output.begin(), available, out);
        std::fill(out + available, out + wanted, 0.0f);
        m_output.erase(m_output.begin(), m_output.begin() + static_cast<std::ptrdiff_t>(available));
    }

private:
    std::uint32_t m_inputChannels = 0;
    std::uint32_t m_outputChannels = 0;
    std::uint32_t m_frameSize = 0;
    std::vector<std::vector<float>> m_input;
    std::vector<float> m_output;
};

} // namespace yqlora
