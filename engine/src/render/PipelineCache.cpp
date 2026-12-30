#include "yqlora/render/PipelineCache.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/render/GpuMesh.hpp"
#include "yqlora/render/ShadowPass.hpp"
#include "yqlora/render/TerrainPass.hpp"

#include <cstddef>
#include <iterator>
#include <map>
#include <stdexcept>

namespace yqlora {

PipelineCache::PipelineCache(rhi::Device& device)
    : m_device(device)
{
}

PipelineCache::~PipelineCache()
{
    // Конвейеры ссылаются на шейдеры: уходят первыми.
    m_pipelines.clear();
}

MeshVertices meshVerticesOf(const DrawItem& item)
{
    if (item.instances) {
        return MeshVertices::Instanced;
    }

    return item.skinCount > 0 ? MeshVertices::Skinned : MeshVertices::Plain;
}

MaterialPass meshPass(MaterialPass plain, MeshVertices vertices)
{
    struct Variants {
        MaterialPass plain;
        MaterialPass skinned;
        MaterialPass instanced;
    };
    static constexpr Variants kVariants[] = {
        {MaterialPass::Surface, MaterialPass::SkinnedSurface, MaterialPass::InstancedSurface},
        {MaterialPass::DepthWritingSurface,
         MaterialPass::SkinnedDepthWritingSurface,
         MaterialPass::InstancedDepthWritingSurface},
        {MaterialPass::ShadowDepth, MaterialPass::SkinnedShadowDepth, MaterialPass::InstancedShadowDepth},
        {MaterialPass::Velocity, MaterialPass::SkinnedVelocity, MaterialPass::InstancedVelocity},
        {MaterialPass::DepthPrepass, MaterialPass::SkinnedDepthPrepass, MaterialPass::InstancedDepthPrepass},
    };
    for (const Variants& variants : kVariants) {
        if (variants.plain == plain) {
            switch (vertices) {
            case MeshVertices::Plain: return variants.plain;
            case MeshVertices::Skinned: return variants.skinned;
            case MeshVertices::Instanced: return variants.instanced;
            }
        }
    }

    return plain;
}

rhi::VertexLayout meshInstanceLayout()
{
    return {
        .stride = sizeof(MeshInstance),
        .attributes = {
            {kInstanceRow0Location, rhi::VertexFormat::Float4, offsetof(MeshInstance, rows)},
            {kInstanceRow1Location, rhi::VertexFormat::Float4, offsetof(MeshInstance, rows) + sizeof(Vec4)},
            {kInstanceRow2Location, rhi::VertexFormat::Float4, offsetof(MeshInstance, rows) + 2 * sizeof(Vec4)},
            {kInstanceTintLocation, rhi::VertexFormat::Float4, offsetof(MeshInstance, tint)},
        },
    };
}

namespace {

rhi::VertexLayout particleInstanceLayout()
{
    return {
        .stride = sizeof(ParticleInstance),
        .attributes = {
            {kParticlePositionSizeLocation, rhi::VertexFormat::Float4, offsetof(ParticleInstance, positionSize)},
            {kParticleColorLocation, rhi::VertexFormat::Float4, offsetof(ParticleInstance, color)},
            {kParticleVelocityRotationLocation,
             rhi::VertexFormat::Float4,
             offsetof(ParticleInstance, velocityRotation)},
            {kParticleFrameLifeLocation, rhi::VertexFormat::Float4, offsetof(ParticleInstance, frameLife)},
        },
    };
}

rhi::BlendMode rhiBlend(MaterialBlend blend)
{
    switch (blend) {
    case MaterialBlend::Opaque: return rhi::BlendMode::Opaque;
    case MaterialBlend::Transparent: return rhi::BlendMode::Alpha;
    case MaterialBlend::Additive: return rhi::BlendMode::Additive;
    }

    return rhi::BlendMode::Opaque;
}

// Состояние конвейера по проходу и материалу.
rhi::PipelineDesc passPipelineDesc(const FrameMaterial& material, MaterialPass pass)
{
    if (pass == MaterialPass::Capture || pass == MaterialPass::Post || pass == MaterialPass::SkyClouds
        || pass == MaterialPass::Decal) {
        // В грань куба целиком, без глубины.
        return {.depthTest = false, .depthWrite = false, .cull = rhi::CullMode::None};
    }
    if (pass == MaterialPass::ShadowDepth || pass == MaterialPass::SkinnedShadowDepth
        || pass == MaterialPass::InstancedShadowDepth) {
        // Как общий шейдер глубины ShadowPass: тень отбрасывают и тонкие
        // поверхности, видимые с одной стороны.
        return {
            .vertexLayout = meshVertexLayout(),
            .instanceLayout = pass == MaterialPass::InstancedShadowDepth ? meshInstanceLayout() : rhi::VertexLayout{},
            .secondVertexLayout = pass == MaterialPass::SkinnedShadowDepth ? skinVertexLayout() : rhi::VertexLayout{},
            .depthTest = true,
            .depthWrite = true,
            .depthBias = ShadowPass::kDepthBias,
            .cull = rhi::CullMode::None,
        };
    }
    if (pass == MaterialPass::Velocity || pass == MaterialPass::SkinnedVelocity || pass == MaterialPass::DepthPrepass
        || pass == MaterialPass::SkinnedDepthPrepass || pass == MaterialPass::InstancedVelocity
        || pass == MaterialPass::InstancedDepthPrepass) {
        const bool skinned = pass == MaterialPass::SkinnedVelocity || pass == MaterialPass::SkinnedDepthPrepass;
        const bool instanced = pass == MaterialPass::InstancedVelocity || pass == MaterialPass::InstancedDepthPrepass;

        return {
            .vertexLayout = meshVertexLayout(),
            .instanceLayout = instanced ? meshInstanceLayout() : rhi::VertexLayout{},
            .secondVertexLayout = skinned ? skinVertexLayout() : rhi::VertexLayout{},
            .depthTest = true,
            .depthWrite = true,
            .cull = material.data->cull == MaterialCull::Back ? rhi::CullMode::Back : rhi::CullMode::None,
        };
    }
    if (pass == MaterialPass::Particle || pass == MaterialPass::ParticleMesh) {
        // Квадрат частицы виден с обеих сторон, отсечение - только у меша.
        const bool mesh = pass == MaterialPass::ParticleMesh;
        const bool over = blendsOver(material.data->blend);

        return {
            .vertexLayout = mesh ? meshVertexLayout() : rhi::VertexLayout{},
            .instanceLayout = particleInstanceLayout(),
            .depthTest = true,
            .depthWrite = !over,
            .cull = mesh && material.data->cull == MaterialCull::Back ? rhi::CullMode::Back : rhi::CullMode::None,
            .blend = rhiBlend(material.data->blend),
        };
    }
    if (pass == MaterialPass::Sky) {
        // Небо на глубине 1: проходит там, где после очистки ничего не нарисовано.
        return {
            .depthTest = true,
            .depthWrite = false,
            .depthCompare = rhi::CompareOp::LessEqual,
            .cull = rhi::CullMode::None,
        };
    }
    if (pass == MaterialPass::ImpostorCapture) {
        // Кадр импостера рисует ближнюю поверхность сам, без смешивания:
        // прозрачное запекатель не берёт.
        return {
            .vertexLayout = meshVertexLayout(),
            .depthTest = true,
            .depthWrite = true,
            .cull = material.data->cull == MaterialCull::Back ? rhi::CullMode::Back : rhi::CullMode::None,
        };
    }
    // Глубину непрозрачного уже нарисовал предпроход тем же положением
    // вершин (invariant gl_Position): проходит только видимая поверхность.
    // Без предпрохода непрозрачное пишет глубину само.
    const bool transparent = blendsOver(material.data->blend);
    const bool writesDepth = pass == MaterialPass::DepthWritingSurface
                             || pass == MaterialPass::SkinnedDepthWritingSurface
                             || pass == MaterialPass::InstancedDepthWritingSurface;
    const bool skinned = pass == MaterialPass::SkinnedSurface || pass == MaterialPass::SkinnedDepthWritingSurface;
    const bool instanced = pass == MaterialPass::InstancedSurface || pass == MaterialPass::InstancedDepthWritingSurface;

    return {
        .vertexLayout = meshVertexLayout(),
        .instanceLayout = instanced ? meshInstanceLayout() : rhi::VertexLayout{},
        .secondVertexLayout = skinned ? skinVertexLayout() : rhi::VertexLayout{},
        .depthTest = true,
        .depthWrite = writesDepth && !transparent,
        .depthCompare = transparent || writesDepth ? rhi::CompareOp::Less : rhi::CompareOp::LessEqual,
        .cull = material.data->cull == MaterialCull::Back ? rhi::CullMode::Back : rhi::CullMode::None,
        .blend = rhiBlend(material.data->blend),
    };
}

// То же, и у шейдера ландшафта - экземпляры четвертей узлов (TerrainInstance).
rhi::PipelineDesc pipelineDesc(const FrameMaterial& material, MaterialPass pass)
{
    rhi::PipelineDesc desc = passPipelineDesc(material, pass);
    if (material.shader->kind == ShaderKind::Terrain) {
        desc.instanceLayout = terrainInstanceLayout();
    }

    return desc;
}

// Шейдер для бэкенда; nullptr - не собрался (сообщение в логе).
std::unique_ptr<rhi::Shader> createShader(rhi::Device& device, const rhi::ShaderDesc& desc)
{
    try {
        return device.createShader(desc);
    } catch (const std::runtime_error& error) {
        log::error("Shader '{}' is not built by the graphics backend: {}", desc.name, error.what());

        return nullptr;
    }
}

} // namespace

const rhi::Pipeline* PipelineCache::get(
    const FrameMaterial& material,
    MaterialPass pass,
    rhi::Format color,
    rhi::Format depth
)
{
    Shaders& shaders = m_shaders.get(material.shaderId, material.shaderRevision, [&] {
        // Прежняя ревизия шейдера сейчас уйдёт: её конвейеры - раньше неё.
        std::erase_if(m_pipelines, [&](const auto& pipeline) {
            return std::get<0>(pipeline.first) == material.shaderId;
        });
        auto created = std::make_unique<Shaders>();
        created->main = createShader(m_device, material.shader->desc);
        if (material.shader->captureDesc) {
            created->capture = createShader(m_device, *material.shader->captureDesc);
        }
        if (material.shader->cloudsDesc) {
            created->clouds = createShader(m_device, *material.shader->cloudsDesc);
        }
        if (material.shader->depthDesc) {
            created->depth = createShader(m_device, *material.shader->depthDesc);
        }
        if (material.shader->skinnedDesc) {
            created->skinned = createShader(m_device, *material.shader->skinnedDesc);
        }
        if (material.shader->skinnedDepthDesc) {
            created->skinnedDepth = createShader(m_device, *material.shader->skinnedDepthDesc);
        }
        if (material.shader->velocityDesc) {
            created->velocity = createShader(m_device, *material.shader->velocityDesc);
        }
        if (material.shader->skinnedVelocityDesc) {
            created->skinnedVelocity = createShader(m_device, *material.shader->skinnedVelocityDesc);
        }
        if (material.shader->instancedDesc) {
            created->instanced = createShader(m_device, *material.shader->instancedDesc);
        }
        if (material.shader->instancedDepthDesc) {
            created->instancedDepth = createShader(m_device, *material.shader->instancedDepthDesc);
        }
        if (material.shader->instancedVelocityDesc) {
            created->instancedVelocity = createShader(m_device, *material.shader->instancedVelocityDesc);
        }

        return created;
    });
    const rhi::Shader* shader = nullptr;
    switch (pass) {
    case MaterialPass::Surface:
    case MaterialPass::DepthWritingSurface:
    case MaterialPass::Sky:
    case MaterialPass::Particle:
    case MaterialPass::ParticleMesh:
    case MaterialPass::Post:
    case MaterialPass::Decal: shader = shaders.main.get(); break;
    case MaterialPass::Capture: shader = shaders.capture.get(); break;
    case MaterialPass::SkyClouds: shader = shaders.clouds.get(); break;
    case MaterialPass::ShadowDepth:
    case MaterialPass::DepthPrepass: shader = shaders.depth.get(); break;
    case MaterialPass::SkinnedSurface:
    case MaterialPass::SkinnedDepthWritingSurface: shader = shaders.skinned.get(); break;
    case MaterialPass::SkinnedShadowDepth:
    case MaterialPass::SkinnedDepthPrepass: shader = shaders.skinnedDepth.get(); break;
    case MaterialPass::Velocity: shader = shaders.velocity.get(); break;
    case MaterialPass::SkinnedVelocity: shader = shaders.skinnedVelocity.get(); break;
    case MaterialPass::InstancedSurface:
    case MaterialPass::InstancedDepthWritingSurface: shader = shaders.instanced.get(); break;
    case MaterialPass::InstancedShadowDepth:
    case MaterialPass::InstancedDepthPrepass: shader = shaders.instancedDepth.get(); break;
    case MaterialPass::InstancedVelocity: shader = shaders.instancedVelocity.get(); break;
    case MaterialPass::ImpostorCapture:
        if (!shaders.impostorTried && material.shader->impostorDesc) {
            shaders.impostor = createShader(m_device, *material.shader->impostorDesc);
        }
        shaders.impostorTried = true;
        shader = shaders.impostor.get();
        break;
    }
    if (!shader) {
        return nullptr;
    }
    const Key key{
        material.shaderId,
        material.shaderRevision,
        pass,
        material.data->blend,
        material.data->cull,
        color,
        depth,
    };
    Entry& entry = m_pipelines[key];
    if (!entry.pipeline) {
        rhi::PipelineDesc desc = pipelineDesc(material, pass);
        desc.shader = shader;
        desc.colorFormat = color;
        desc.depthFormat = depth;
        entry.pipeline = m_device.createPipeline(std::move(desc));
    }
    entry.lastUsedFrame = m_frame;

    return entry.pipeline.get();
}

void PipelineCache::endFrame()
{
    ++m_frame;
    for (auto it = m_pipelines.begin(); it != m_pipelines.end();) {
        const bool unused = m_frame - it->second.lastUsedFrame > GpuResourceCache<rhi::Shader>::kUnusedFramesToKeep;
        it = unused ? m_pipelines.erase(it) : std::next(it);
    }
    m_shaders.endFrame();
}

} // namespace yqlora
