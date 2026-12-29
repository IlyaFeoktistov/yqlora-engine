#include "yqlora/render/DecalTable.hpp"

#include "yqlora/render/DecalAtlas.hpp"
#include "yqlora/render/DecalGrid.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/ViewPass.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <span>
#include <string_view>
#include <vector>

namespace yqlora {

namespace {

using Texel = std::array<std::uint32_t, 4>;

// Места полей декали в её строке таблицы; повторяют decals.glsl.
enum DecalTexel : std::size_t {
    // Три строки матрицы из мира в коробку декали (четвёртая - 0, 0, 0, 1).
    kRowX = 0,
    kRowY = 1,
    kRowZ = 2,
    // Непрозрачность, порог гашения по углу, слой картинки, яркость
    // свечения в нитах.
    kParams = 3,
    // Насколько меняет цвет, нормали, шероховатость, металличность.
    kAffects = 4,
    // x - слои, на которые ложится (LayerMask).
    kLayers = 5,
};
static_assert(kLayers + 1 == DecalTable::kDecalTexels);

Texel bitsOf(const Vec4& value)
{
    return {
        std::bit_cast<std::uint32_t>(value.x),
        std::bit_cast<std::uint32_t>(value.y),
        std::bit_cast<std::uint32_t>(value.z),
        std::bit_cast<std::uint32_t>(value.w),
    };
}

float decalNumber(const FrameMaterial& material, std::string_view field, float fallback)
{
    return materialNumber(material, nullptr, field).value_or(fallback);
}

// Строк текстуры шириной width, чтобы влезло count значений: не меньше
// одной, степень двойки (растёт вдвое, а не на строку каждый кадр).
int rowsFor(std::size_t count, int width)
{
    const auto rows = std::max<std::size_t>((count + static_cast<std::size_t>(width) - 1) / width, 1);

    return static_cast<int>(std::bit_ceil(rows));
}

// Текстура format шириной width и хотя бы rows строк: прежняя, если в ней
// хватает строк. true - текстура новая.
bool ensure(rhi::Device& device, std::unique_ptr<rhi::Texture>& texture, rhi::Format format, int width, int rows)
{
    if (texture && texture->desc().height >= rows) {
        return false;
    }
    texture = device.createTexture({.width = width, .height = rows, .format = format, .usage = rhi::kSampled});

    return true;
}

} // namespace

DecalTable::DecalTable(const RenderContext& context)
    : m_context(context)
    , m_sampler(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

DecalTable::~DecalTable() = default;

DecalTable::Frame DecalTable::addTo(RenderGraph& graph, const FrameData& frame, const DecalAtlas& atlas)
{
    constexpr int kTableWidth = kDecalsPerRow * kDecalTexels;
    ensure(m_context.device, m_table, kTableFormat, kTableWidth, rowsFor(frame.decals.size(), kDecalsPerRow));
    if (!frame.decals.empty()) {
        const int rows = (static_cast<int>(frame.decals.size()) + kDecalsPerRow - 1) / kDecalsPerRow;
        std::vector<Texel> texels(static_cast<std::size_t>(rows) * kTableWidth, Texel{});
        for (std::size_t i = 0; i < frame.decals.size(); ++i) {
            const DecalData& decal = frame.decals[i];
            const FrameMaterial& material = frame.materials[decal.material];
            const std::optional<int> layer = atlas.layerOf(material.id);
            const std::span<Texel> entry(texels.data() + i * kDecalTexels, kDecalTexels);
            const Mat4 rows4 = glm::transpose(decal.worldToDecal);
            entry[kRowX] = bitsOf(rows4[0]);
            entry[kRowY] = bitsOf(rows4[1]);
            entry[kRowZ] = bitsOf(rows4[2]);
            // Слоя не хватило: декаль не видна.
            entry[kParams] = bitsOf(Vec4(
                layer ? decal.opacity : 0.0f,
                decal.angleFade,
                static_cast<float>(layer.value_or(0)),
                std::max(decalNumber(material, "emissionIntensity", 0.0f), 0.0f)
            ));
            entry[kAffects] = bitsOf(Vec4(
                decalNumber(material, "affectsColor", 1.0f),
                decalNumber(material, "affectsNormal", 1.0f),
                decalNumber(material, "affectsRoughness", 1.0f),
                decalNumber(material, "affectsMetallic", 1.0f)
            ));
            entry[kLayers] = {decal.layers, 0U, 0U, 0U};
        }
        m_context.device
            .writeTexture(*m_table, {.width = kTableWidth, .height = rows}, std::as_bytes(std::span(texels)));
    }

    // Кадр, собранный без сетки (тесты), - пустая сетка.
    static const std::vector<std::uint32_t> kEmpty(kDecalGridHeader, 0U);
    const std::vector<std::uint32_t>& cells = frame.decalGrid.cells.empty() ? kEmpty : frame.decalGrid.cells;
    const bool gridReplaced = ensure(
        m_context.device,
        m_grid,
        kGridFormat,
        kDecalGridWidth,
        rowsFor(cells.size(), kDecalGridWidth)
    );
    if (gridReplaced || !m_gridLoaded || frame.decalGrid.key != m_gridKey) {
        const int rows = static_cast<int>((cells.size() + kDecalGridWidth - 1) / kDecalGridWidth);
        std::vector<std::uint32_t> padded(static_cast<std::size_t>(rows) * kDecalGridWidth, 0U);
        std::ranges::copy(cells, padded.begin());
        m_context.device
            .writeTexture(*m_grid, {.width = kDecalGridWidth, .height = rows}, std::as_bytes(std::span(padded)));
        m_gridKey = frame.decalGrid.key;
        m_gridLoaded = true;
        ++m_gridUploads;
    }

    return {
        .table = graph.import(*m_table, rhi::ResourceState::ShaderRead),
        .grid = graph.import(*m_grid, rhi::ResourceState::ShaderRead),
    };
}

} // namespace yqlora
