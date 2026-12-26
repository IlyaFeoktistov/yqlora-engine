#pragma once

#include <DetourCommon.h>
#include <DetourStatus.h>
#include <DetourTileCache.h>
#include <DetourTileCacheBuilder.h>

#include <cstring>

namespace yqlora {

// Слои карты хранятся без сжатия: их немного, а сжатие - лишняя зависимость.
// DetourTileCache всё равно просит "сжиматель": он копирует байты как есть.
// Один на запекание и движок, поэтому в заголовке.
class NavigationTileCompressor final : public dtTileCacheCompressor {
public:
    int maxCompressedSize(const int bufferSize) override
    {
        return bufferSize;
    }

    dtStatus compress(
        const unsigned char* buffer,
        const int bufferSize,
        unsigned char* compressed,
        const int maxCompressedSize,
        int* compressedSize
    ) override
    {
        if (bufferSize > maxCompressedSize) {
            return DT_FAILURE | DT_BUFFER_TOO_SMALL;
        }
        std::memcpy(compressed, buffer, static_cast<std::size_t>(bufferSize));
        *compressedSize = bufferSize;

        return DT_SUCCESS;
    }

    dtStatus decompress(
        const unsigned char* compressed,
        const int compressedSize,
        unsigned char* buffer,
        const int maxBufferSize,
        int* bufferSize
    ) override
    {
        if (compressedSize > maxBufferSize) {
            return DT_FAILURE | DT_BUFFER_TOO_SMALL;
        }
        std::memcpy(buffer, compressed, static_cast<std::size_t>(compressedSize));
        *bufferSize = compressedSize;

        return DT_SUCCESS;
    }
};

// Ярусов в тайле в среднем не больше этого (пол, мост над ним, крыша):
// предел тайлов карты считается с этим запасом.
inline constexpr int kExpectedLayersPerTile = 4;
// Насколько контур многоугольника может отойти от краёв клеток, в клетках.
inline constexpr float kNavigationMaxContourError = 1.3f;

} // namespace yqlora
