#include "yqlora/import/ShaderLoader.hpp"

#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/import/ShaderDataBuild.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/shader/EngineShaders.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <array>

namespace yqlora {

namespace fs = std::filesystem;

namespace {

constexpr char kProfileVersionKey[] = "profileVersion";

// Папка проекта по полному и относительному пути файла.
fs::path projectRoot(const LoadRequest& request)
{
    fs::path root = request.file;
    for (auto part = request.relative.begin(); part != request.relative.end(); ++part) {
        root = root.parent_path();
    }

    return root;
}

} // namespace

ShaderLoader::ShaderLoader()
    : SourceLoader(shaderSourceFormat())
{
}

LoadResult ShaderLoader::load(const LoadRequest& request) const
{
    LoadResult result;
    result.importUpdate[kProfileVersionKey] = kShaderProfileVersion;
    if (const auto version = request.import.find(kProfileVersionKey);
        version != request.import.end() && *version != kShaderProfileVersion) {
        result.importUpdate = nlohmann::json::object();
        result.error = "the shader is written for shader profile " + version->dump() + ", the engine has "
                       + std::to_string(kShaderProfileVersion) + "; upgrade the project";

        return result;
    }

    // Пути внутри компилятора - от папки проекта: так их видно в ошибках, а
    // подключение не выходит за пределы проекта.
    const fs::path root = projectRoot(request);
    ShaderCompiler compiler([&](const std::string& path) -> std::optional<std::string> {
        const fs::path relative = fromUtf8(path).lexically_normal();
        if (relative.empty() || relative.is_absolute() || *relative.begin() == "..") {
            return std::nullopt;
        }

        return platform::readFile(root / relative);
    });
    const std::string path = toGenericUtf8(request.relative);
    ShaderDataResult built = buildShaderData(compiler, path, toUtf8(request.relative.stem()), kEngineBlocks);
    for (const std::string& include : built.includes) {
        if (!include.starts_with(kEngineShaderScheme)) {
            result.dependencies.push_back(root / fromUtf8(include));
        }
    }
    if (!built.data) {
        result.error = "the shader does not compile:";
        for (const ShaderMessage& message : built.errors) {
            result.error += "\n" + formatShaderMessage(message);
        }

        return result;
    }
    result.resources.push_back(makeLoadedResource({}, std::move(*built.data)));

    return result;
}

} // namespace yqlora
