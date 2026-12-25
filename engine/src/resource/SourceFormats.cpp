#include "yqlora/resource/SourceFormats.hpp"

#include "yqlora/animation/Animation.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/material/MaterialData.hpp"
#include "yqlora/model/ModelData.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/SkinData.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/shader/EngineShaders.hpp"
#include "yqlora/shader/ShaderData.hpp"

#include <array>

namespace yqlora {

namespace {

constexpr std::array<std::string_view, 2> kGltfExtensions{".gltf", ".glb"};
constexpr std::array<std::string_view, 5> kGltfNested{
    MeshData::kResourceKind,
    MaterialData::kResourceKind,
    TextureData::kResourceKind,
    SkinData::kResourceKind,
    AnimationData::kResourceKind,
};
constexpr std::array<std::string_view, 6> kImageExtensions{".png", ".jpg", ".jpeg", ".tga", ".bmp", ".hdr"};
constexpr std::array<std::string_view, 1> kShaderExtensions{kShaderFileExtension};
// Версии разбора: растут с каждым изменением того, что загрузчик делает из
// файла (подготовленное прежней версией готовится заново).
constexpr std::uint32_t kGltfVersion = 3;
constexpr std::uint32_t kImageVersion = 1;

} // namespace

const SourceFormat& gltfSourceFormat()
{
    static const SourceFormat format{kGltfExtensions, ModelData::kResourceKind, kGltfNested, kGltfVersion};

    return format;
}

const SourceFormat& imageSourceFormat()
{
    static const SourceFormat format{kImageExtensions, TextureData::kResourceKind, {}, kImageVersion};

    return format;
}

const SourceFormat& shaderSourceFormat()
{
    // Шейдер проекта подключает <yqlora/...>: новые исходники движка
    // готовят его заново.
    static const SourceFormat format = [] {
        constexpr unsigned kHalfBits = 32;
        const std::uint64_t hash = engineShaderSourcesHash();

        return SourceFormat{
            kShaderExtensions,
            ShaderData::kResourceKind,
            {},
            static_cast<std::uint32_t>(hash ^ (hash >> kHalfBits)),
        };
    }();

    return format;
}

LoadResult CookedOnlyLoader::load(const LoadRequest& request) const
{
    return loadError(
        "'" + toGenericUtf8(request.relative.empty() ? request.file : request.relative)
        + "' is not cooked, and this program has no importer (yqlora_import); open the project in the editor once"
    );
}

} // namespace yqlora
