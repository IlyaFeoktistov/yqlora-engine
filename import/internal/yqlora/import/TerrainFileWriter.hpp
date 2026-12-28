#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/terrain/TerrainData.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace yqlora {

// Пишет ландшафт в файл .yterrain (см. terrainFromBytes). Помнит сжатые
// плитки прошлой записи с ключами их содержимого и пережимает только те,
// что изменились: после мазка кистью файл в сотни мегабайт пишется за
// время нескольких плиток. Один писатель - на один ландшафт.
class YQLORA_IMPORT_API TerrainFileWriter {
public:
    // Байты файла; nullopt, если размеры не годятся или zstd не смог.
    std::optional<std::vector<std::uint8_t>> bytes(const TerrainData& data);

    // Атомарно (platform::writeFileAtomically).
    bool write(const std::filesystem::path& file, const TerrainData& data);

    // Сколько плиток пережато последней записью.
    std::size_t compressedTiles() const
    {
        return m_compressedTiles;
    }

private:
    struct PackedTile {
        std::uint64_t key = 0;
        std::vector<std::uint8_t> bytes;
    };

    // Плитки по картам в порядке terrainMaps.
    std::vector<std::vector<PackedTile>> m_tiles;
    std::size_t m_compressedTiles = 0;
};

} // namespace yqlora
