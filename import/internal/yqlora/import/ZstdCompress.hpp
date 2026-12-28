#pragma once

#include "yqlora/import/ImportExport.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace yqlora {

// Уровень сжатия zstd по умолчанию: быстро, когда пишут часто (правки кистью).
inline constexpr int kDefaultZstdLevel = 3;

// Сжатые zstd байты одним кадром с размером и контрольной суммой: порча
// видна при распаковке, а читатель знает размер до неё. nullopt, если zstd
// не смог.
YQLORA_IMPORT_API std::optional<std::vector<std::uint8_t>> zstdCompress(
    std::span<const std::uint8_t> bytes,
    int level = kDefaultZstdLevel
);

} // namespace yqlora
