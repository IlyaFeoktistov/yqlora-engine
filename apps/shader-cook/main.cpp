#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/import/EngineShaderCook.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/shader/EngineShaderPack.hpp"

#include <cstdio>
#include <exception>
#include <string_view>

// yqlora-shader-cook <файл набора>: компилирует программы проходов и
// встроенные шейдеры движка и пишет их набором. Ошибка шейдера - ошибка
// сборки движка.
int main(int argc, char** argv)
{
    if (argc != 2) {
        std::fputs("usage: yqlora-shader-cook <output file>\n", stderr);

        return 2;
    }
    try {
        const std::vector<std::uint8_t> bytes = yqlora::writeEngineShaderPack(yqlora::cookEngineShaderPack());
        const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        if (!yqlora::platform::writeFileAtomically(yqlora::fromUtf8(argv[1]), text)) {
            std::fprintf(stderr, "yqlora-shader-cook: cannot write %s\n", argv[1]);

            return 1;
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "yqlora-shader-cook: %s\n", e.what());

        return 1;
    }

    return 0;
}
