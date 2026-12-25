#pragma once

#include "yqlora/core/Export.hpp"

#include <cstdint>
#include <memory>
#include <span>

namespace yqlora {

struct AudioClipData;

// Кадры звука по порядку: из памяти у Decompress, декодированием файла у
// Stream. Держит звук, пока читает. Источник miniaudio (dataSource) - для
// звука в мире; один читатель - одно воспроизведение.
class YQLORA_API AudioClipReader {
public:
    explicit AudioClipReader(std::shared_ptr<const AudioClipData> clip);
    ~AudioClipReader();

    AudioClipReader(const AudioClipReader&) = delete;
    AudioClipReader& operator=(const AudioClipReader&) = delete;

    // Открылся ли звук: у пустого или битого - нет.
    bool valid() const
    {
        return m_source != nullptr;
    }

    // Следующие кадры в out, по channels чисел на кадр; сколько кадров
    // прочитано, в конце звука - меньше, чем помещается.
    std::uint64_t read(std::span<float> out);

    // Перейти к кадру frame (не дальше конца).
    bool seek(std::uint64_t frame);

    // ma_data_source* (в miniaudio это void*); nullptr у невалидного.
    void* dataSource() const
    {
        return m_source;
    }

private:
    struct Source;

    std::shared_ptr<const AudioClipData> m_clip;
    std::unique_ptr<Source> m_state;
    void* m_source = nullptr;
};

} // namespace yqlora
