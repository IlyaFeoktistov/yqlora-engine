#include "yqlora/shader/EngineShaders.hpp"

#include "EmbeddedShaders.hpp"

#define XXH_INLINE_ALL
#include <xxhash.h>

namespace yqlora {

std::optional<std::string_view> engineShaderFile(std::string_view path)
{
    for (const auto& [filePath, text] : shaders::kEmbeddedShaders) {
        if (filePath == path) {
            return text;
        }
    }

    return std::nullopt;
}

std::uint64_t engineShaderSourcesHash()
{
    static const std::uint64_t hash = [] {
        XXH3_state_t* state = XXH3_createState();
        XXH3_64bits_reset(state);
        for (const auto& [filePath, text] : shaders::kEmbeddedShaders) {
            // Путь тоже: переименованный файл - другая библиотека шейдеров.
            XXH3_64bits_update(state, filePath.data(), filePath.size());
            XXH3_64bits_update(state, text.data(), text.size());
        }
        const std::uint64_t result = XXH3_64bits_digest(state);
        XXH3_freeState(state);

        return result;
    }();

    return hash;
}

} // namespace yqlora
