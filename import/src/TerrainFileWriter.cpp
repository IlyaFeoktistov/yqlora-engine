#include "yqlora/import/TerrainFileWriter.hpp"

#include "yqlora/import/ZstdCompress.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/resource/ByteStream.hpp"

#define XXH_INLINE_ALL
#include <xxhash.h>

#include <string>

namespace yqlora {

std::optional<std::vector<std::uint8_t>> TerrainFileWriter::bytes(const TerrainData& data)
{
    std::string error;
    if (!validTerrainSettings(data.settings, error)) {
        return std::nullopt;
    }
    ByteWriter writer;
    for (const char c : kTerrainFileMagic) {
        writer.write(c);
    }
    writer.writeJson(terrainHeaderToJson(data.settings));
    const auto maps = terrainMaps(data);
    m_tiles.resize(maps.size());
    m_compressedTiles = 0;
    for (std::size_t m = 0; m < maps.size(); ++m) {
        const TerrainMap<const std::uint8_t>& map = maps[m];
        std::vector<PackedTile>& packed = m_tiles[m];
        packed.resize(static_cast<std::size_t>(terrainTileCount(map.side)));
        for (int index = 0; index < terrainTileCount(map.side); ++index) {
            const std::vector<std::uint8_t> tile = terrainTileBytes(map, index);
            PackedTile& cached = packed[static_cast<std::size_t>(index)];
            // Размер в ключе: плитка того же содержимого, но другой формы
            // (сменилось разрешение) - уже другая плитка.
            const std::uint64_t key = XXH3_64bits_withSeed(tile.data(), tile.size(), tile.size());
            if (cached.bytes.empty() || cached.key != key) {
                auto compressed = zstdCompress(tile);
                if (!compressed) {
                    return std::nullopt;
                }
                cached = {key, std::move(*compressed)};
                ++m_compressedTiles;
            }
            writer.writeArray(std::span<const std::uint8_t>(cached.bytes));
        }
    }

    return writer.take();
}

bool TerrainFileWriter::write(const std::filesystem::path& file, const TerrainData& data)
{
    const auto fileBytes = bytes(data);

    return fileBytes
           && platform::writeFileAtomically(
               file,
               {reinterpret_cast<const char*>(fileBytes->data()), fileBytes->size()}
           );
}

} // namespace yqlora
