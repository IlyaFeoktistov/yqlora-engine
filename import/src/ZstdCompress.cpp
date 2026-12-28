#include "yqlora/import/ZstdCompress.hpp"

#include <zstd.h>

namespace yqlora {

std::optional<std::vector<std::uint8_t>> zstdCompress(std::span<const std::uint8_t> bytes, int level)
{
    ZSTD_CCtx* context = ZSTD_createCCtx();
    ZSTD_CCtx_setParameter(context, ZSTD_c_compressionLevel, level);
    ZSTD_CCtx_setParameter(context, ZSTD_c_checksumFlag, 1);
    std::vector<std::uint8_t> packed(ZSTD_compressBound(bytes.size()));
    const std::size_t size = ZSTD_compress2(context, packed.data(), packed.size(), bytes.data(), bytes.size());
    ZSTD_freeCCtx(context);
    if (ZSTD_isError(size)) {
        return std::nullopt;
    }
    packed.resize(size);

    return packed;
}

} // namespace yqlora
