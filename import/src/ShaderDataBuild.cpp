#include "yqlora/import/ShaderDataBuild.hpp"

#include "yqlora/import/MaterialAnnotations.hpp"
#include "yqlora/import/ShaderAnnotations.hpp"
#include "yqlora/import/ShaderBuild.hpp"
#include "yqlora/shader/EngineShaders.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Набор материала: блок Material на привязке 0, остальное - текстуры.
void collectMaterial(const rhi::ShaderReflection& reflection, ShaderData& data, std::vector<std::string>& errors)
{
    for (const rhi::ShaderBinding& binding : reflection.bindings) {
        if (binding.slot.set != kMaterialSet) {
            continue;
        }
        if (binding.kind == rhi::BindingKind::Texture) {
            data.textures.push_back({.name = binding.name, .slot = binding.slot, .dimension = binding.dimension});
            continue;
        }
        if (binding.slot != kMaterialBlockSlot || binding.name != kMaterialBlockName) {
            errors.push_back(
                "uniform block '" + binding.name
                + "': the material set holds only the Material block at binding 0 and textures"
            );
            continue;
        }
        data.materialSize = binding.size;
        for (const rhi::UniformField& field : binding.fields) {
            data.fields.push_back({
                .name = field.name,
                .type = field.type,
                .offset = field.offset,
                .size = field.size,
                // Массив материал не задаёт: у него нет значения по умолчанию.
                .defaultValue = std::vector<float>(field.arraySize == 0 ? rhi::componentCount(field.type) : 0, 0.0f),
            });
        }
    }
    std::ranges::sort(data.textures, {}, [](const MaterialTexture& texture) {
        return texture.slot.binding;
    });
}

} // namespace

ShaderDataResult buildShaderData(
    ShaderCompiler& compiler,
    const std::string& path,
    std::string name,
    std::span<const UniformLayout* const> layouts
)
{
    ShaderDataResult result;
    ShaderBuildResult built = buildShader(
        compiler,
        {.name = std::move(name), .vertexPath = path, .fragmentPath = path, .layouts = layouts}
    );
    result.includes = std::move(built.includes);
    result.errors = std::move(built.errors);
    if (!built.desc) {
        return result;
    }

    ShaderData data;
    const auto includes = [&](std::string_view file) {
        return std::ranges::find(result.includes, engineShaderPath(file)) != result.includes.end();
    };
    if (includes(kPostShaderInclude)) {
        // Эффект кадра: ни теней, ни скинов, ни векторов движения.
        data.kind = ShaderKind::Post;
    } else if (includes(kDecalShaderInclude)) {
        // Поверхность декали запекается в слои по всему слою, как эффект кадра.
        data.kind = ShaderKind::Decal;
    } else if (includes(kTerrainShaderInclude)) {
        // Ландшафт отбрасывает тени и рисуется предпроходом, но скина у него нет.
        data.kind = ShaderKind::Terrain;
        ShaderBuildResult depth = buildShader(
            compiler,
            {
                .name = built.desc->name,
                .vertexPath = path,
                .fragmentPath = path,
                .defines = {{.name = kDepthDefine}},
                .layouts = layouts,
            }
        );
        result.errors.insert(result.errors.end(), depth.errors.begin(), depth.errors.end());
        data.depthDesc = std::move(depth.desc);
    } else if (includes(kParticlesShaderInclude)) {
        // Частицы не отбрасывают теней: варианта глубины нет.
        data.kind = ShaderKind::Particle;
    } else if (includes(kSkyShaderInclude)) {
        data.kind = ShaderKind::Sky;
        ShaderBuildResult capture = buildShader(
            compiler,
            {
                .name = built.desc->name,
                .vertexPath = path,
                .fragmentPath = path,
                .defines = {{.name = kSkyCaptureDefine}},
                .layouts = layouts,
            }
        );
        result.errors.insert(result.errors.end(), capture.errors.begin(), capture.errors.end());
        data.captureDesc = std::move(capture.desc);
        if (includes(kCloudsShaderInclude)) {
            ShaderBuildResult clouds = buildShader(
                compiler,
                {
                    .name = built.desc->name,
                    .vertexPath = path,
                    .fragmentPath = path,
                    .defines = {{.name = kSkyCloudsDefine}},
                    .layouts = layouts,
                }
            );
            result.errors.insert(result.errors.end(), clouds.errors.begin(), clouds.errors.end());
            data.cloudsDesc = std::move(clouds.desc);
        }
    } else {
        ShaderBuildResult depth = buildShader(
            compiler,
            {
                .name = built.desc->name,
                .vertexPath = path,
                .fragmentPath = path,
                .defines = {{.name = kDepthDefine}},
                .layouts = layouts,
            }
        );
        result.errors.insert(result.errors.end(), depth.errors.begin(), depth.errors.end());
        data.depthDesc = std::move(depth.desc);
        // Варианты для мешей со скином: тот же файл с YQLORA_SKINNED.
        for (const bool depthOnly : {false, true}) {
            std::vector<ShaderDefine> defines{{.name = kSkinnedDefine}};
            if (depthOnly) {
                defines.push_back({.name = kDepthDefine});
            }
            ShaderBuildResult skinned = buildShader(
                compiler,
                {
                    .name = built.desc->name,
                    .vertexPath = path,
                    .fragmentPath = path,
                    .defines = std::move(defines),
                    .layouts = layouts,
                }
            );
            result.errors.insert(result.errors.end(), skinned.errors.begin(), skinned.errors.end());
            (depthOnly ? data.skinnedDepthDesc : data.skinnedDesc) = std::move(skinned.desc);
        }
        // Варианты для мешей экземплярами: тот же файл с YQLORA_INSTANCED,
        // цвет, глубина и векторы движения.
        struct Instanced {
            const char* stage;
            std::optional<rhi::ShaderDesc> ShaderData::* desc;
        };
        for (const Instanced& variant : {
                 Instanced{nullptr, &ShaderData::instancedDesc},
                 Instanced{kDepthDefine, &ShaderData::instancedDepthDesc},
                 Instanced{kVelocityDefine, &ShaderData::instancedVelocityDesc},
             }) {
            std::vector<ShaderDefine> defines{{.name = kInstancedDefine}};
            if (variant.stage) {
                defines.push_back({.name = variant.stage});
            }
            ShaderBuildResult instanced = buildShader(
                compiler,
                {
                    .name = built.desc->name,
                    .vertexPath = path,
                    .fragmentPath = path,
                    .defines = std::move(defines),
                    .layouts = layouts,
                }
            );
            result.errors.insert(result.errors.end(), instanced.errors.begin(), instanced.errors.end());
            data.*variant.desc = std::move(instanced.desc);
        }
        ShaderBuildResult impostor = buildShader(
            compiler,
            {
                .name = built.desc->name,
                .vertexPath = path,
                .fragmentPath = path,
                .defines = {{.name = kImpostorCaptureDefine}},
                .layouts = layouts,
            }
        );
        result.errors.insert(result.errors.end(), impostor.errors.begin(), impostor.errors.end());
        data.impostorDesc = std::move(impostor.desc);
    }
    if (data.kind == ShaderKind::Surface || data.kind == ShaderKind::Terrain) {
        for (const bool skinned : {false, true}) {
            if (skinned && data.kind == ShaderKind::Terrain) {
                continue;
            }
            std::vector<ShaderDefine> defines{{.name = kVelocityDefine}};
            if (skinned) {
                defines.push_back({.name = kSkinnedDefine});
            }
            ShaderBuildResult velocity = buildShader(
                compiler,
                {
                    .name = built.desc->name,
                    .vertexPath = path,
                    .fragmentPath = path,
                    .defines = std::move(defines),
                    .layouts = layouts,
                }
            );
            result.errors.insert(result.errors.end(), velocity.errors.begin(), velocity.errors.end());
            (skinned ? data.skinnedVelocityDesc : data.velocityDesc) = std::move(velocity.desc);
        }
    }
    std::vector<std::string> materialErrors;
    collectMaterial(built.desc->reflection, data, materialErrors);
    for (std::string& text : materialErrors) {
        result.errors.push_back({.file = path, .line = 0, .text = std::move(text)});
    }

    // Файл только что скомпилировался, поэтому он есть.
    const AnnotationParseResult parsed = parseShaderAnnotations(compiler.read(path).value_or(""), path);
    result.errors.insert(result.errors.end(), parsed.errors.begin(), parsed.errors.end());
    for (const AnnotatedDeclaration& declaration : parsed.declarations) {
        // Объявление, которым шейдер не пользуется, в отражение не попадает:
        // его пометкам нечего описывать.
        if (declaration.texture) {
            if (const auto it = std::ranges::find(data.textures, declaration.name, &MaterialTexture::name);
                it != data.textures.end()) {
                applyAnnotations(declaration, *it, path, result.errors);
            }
        } else if (
            const auto it = std::ranges::find(data.fields, declaration.name, &MaterialField::name);
            it != data.fields.end()
        ) {
            applyAnnotations(declaration, *it, path, result.errors);
        }
    }
    if (result.errors.empty()) {
        data.desc = std::move(*built.desc);
        result.data = std::move(data);
    }

    return result;
}

} // namespace yqlora
