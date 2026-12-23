#include "yqlora/shader/EngineShaderPack.hpp"

#include "yqlora/core/AppPaths.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/resource/CookedFormat.hpp"
#include "yqlora/shader/EngineShaders.hpp"
#include "yqlora/shader/ShaderCooked.hpp"

#include <stdexcept>

namespace yqlora {

namespace {

// "YQSH" в начале файла.
constexpr std::uint32_t kMagic = 0x48535159;
constexpr std::uint32_t kPackVersion = 1;

std::runtime_error packError(const std::string& text)
{
    return std::runtime_error("Engine shaders: " + text + "; rebuild the engine (yqlora-shader-cook)");
}

} // namespace

std::vector<std::uint8_t> writeEngineShaderPack(const EngineShaderPack& pack)
{
    const CookedFormat format = shaderCookedFormat();
    ByteWriter out;
    out.write(kMagic);
    out.write(kPackVersion);
    out.write(format.version);
    out.write(pack.sourcesHash);
    out.writeSize(pack.programs.size());
    for (const auto& [name, desc] : pack.programs) {
        out.writeString(name);
        writeShaderDesc(desc, out);
    }
    out.writeSize(pack.builtins.size());
    for (const auto& [file, shader] : pack.builtins) {
        out.writeString(file);
        ByteWriter data;
        format.write(&shader, data);
        out.writeArray(std::span<const std::uint8_t>(data.bytes()));
    }

    return out.take();
}

std::optional<EngineShaderPack> readEngineShaderPack(std::span<const std::uint8_t> bytes)
{
    const CookedFormat format = shaderCookedFormat();
    ByteReader in(bytes);
    if (in.read<std::uint32_t>() != kMagic || in.read<std::uint32_t>() != kPackVersion
        || in.read<std::uint32_t>() != format.version) {
        return std::nullopt;
    }
    EngineShaderPack pack;
    pack.sourcesHash = in.read<std::uint64_t>();
    const std::size_t programs = in.readSize();
    for (std::size_t i = 0; i < programs && !in.failed(); ++i) {
        std::string name = in.readString();
        pack.programs[std::move(name)] = readShaderDesc(in);
    }
    const std::size_t builtins = in.readSize();
    for (std::size_t i = 0; i < builtins && !in.failed(); ++i) {
        std::string file = in.readString();
        const std::vector<std::uint8_t> data = in.readArray<std::uint8_t>();
        ByteReader dataIn(data);
        const auto shader = format.read(dataIn);
        if (!shader) {
            return std::nullopt;
        }
        pack.builtins[std::move(file)] = *static_cast<const ShaderData*>(shader.get());
    }
    if (!in.finished()) {
        return std::nullopt;
    }

    return pack;
}

const EngineShaderPack& engineShaderPack()
{
    static const EngineShaderPack pack = [] {
        const auto file = assetsDirectory() / kEngineShaderPackFile;
        const auto bytes = platform::readFile(file);
        if (!bytes) {
            throw packError("'" + toUtf8(file) + "' is missing");
        }
        auto read = readEngineShaderPack(
            std::span(reinterpret_cast<const std::uint8_t*>(bytes->data()), bytes->size())
        );
        if (!read) {
            throw packError("'" + toUtf8(file) + "' is damaged or of another version");
        }
        if (read->sourcesHash != engineShaderSourcesHash()) {
            throw packError("'" + toUtf8(file) + "' is made from other shader sources");
        }

        return std::move(*read);
    }();

    return pack;
}

rhi::ShaderDesc engineProgram(std::string_view name, std::span<const UniformLayout* const> layouts)
{
    const auto& programs = engineShaderPack().programs;
    const auto found = programs.find(name);
    if (found == programs.end()) {
        throw packError("no program '" + std::string(name) + "'");
    }
    std::string errors;
    for (const UniformLayout* layout : layouts) {
        for (const std::string& error : checkUniformLayout(found->second.reflection, *layout)) {
            errors += "\n" + error;
        }
    }
    if (!errors.empty()) {
        throw std::runtime_error("Engine program '" + std::string(name) + "' does not match C++:" + errors);
    }

    return found->second;
}

const ShaderData& engineBuiltinShader(std::string_view file)
{
    const auto& builtins = engineShaderPack().builtins;
    const auto found = builtins.find(file);
    if (found == builtins.end()) {
        throw packError("no built-in shader '" + std::string(file) + "'");
    }

    return found->second;
}

} // namespace yqlora
