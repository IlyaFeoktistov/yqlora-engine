#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/rhi/Device.hpp"
#include "yqlora/scene/NodeId.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Чья текстура истории: вид кадра (цель, куда рисуется кадр, и камера
// вида) и что в ней лежит. Окно сцены и окно игры смотрят одной камерой, но
// цели у них разные, и истории тоже.
struct HistoryKey {
    const void* target = nullptr;
    NodeId camera = 0;
    std::string_view name;
};

// Текстуры, которые живут между кадрами одного вида: привыкшая экспозиция,
// прошлый кадр сглаживания. У каждой истории две текстуры, они меняются
// ролями каждый кадр: проход читает то, что записано в прошлом кадре, и
// пишет новое во вторую (читать текстуру, в которую рисуешь, граф не
// даёт). Граф берёт их через import. История вида, которого не было
// kUnusedFramesToKeep кадров, освобождается.
class YQLORA_API HistoryTextures {
public:
    static constexpr std::uint64_t kUnusedFramesToKeep = 60;

    explicit HistoryTextures(rhi::Device& device)
        : m_device(device)
    {
    }

    struct Acquired {
        // Записанное в прошлом кадре.
        rhi::Texture& previous;
        // Куда писать в этом кадре; в следующем она станет previous.
        rhi::Texture& current;
        // В previous ничего нет: история новая, другого размера или формата
        // или пропустила кадр (вид не рисовался). Проход начинает с нуля.
        bool fresh = false;
    };

    // История key вида desc. Повторный вызов в том же кадре даёт те же
    // текстуры; другой desc - новые текстуры с нуля.
    Acquired acquire(const HistoryKey& key, const rhi::TextureDesc& desc);

    // Кадр показан: давно не нужные истории удаляются.
    void endFrame();

    std::size_t size() const
    {
        return m_entries.size();
    }

private:
    struct Entry {
        const void* target = nullptr;
        NodeId camera = 0;
        std::string name;
        std::unique_ptr<rhi::Texture> textures[2];
        // Номер текстуры, записанной последней (current последнего кадра).
        std::size_t latest = 0;
        std::uint64_t lastUsedFrame = 0;
    };

    rhi::Device& m_device;
    std::vector<Entry> m_entries;
    std::uint64_t m_frame = 0;
};

} // namespace yqlora
