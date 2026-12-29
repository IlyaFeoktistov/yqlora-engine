#pragma once

#include "yqlora/rhi/RhiTypes.hpp"

#include <cstddef>

namespace yqlora::rhi {

class CommandList;

// Как текстурой пользуются, можно сочетать.
enum TextureUsage : unsigned {
    kSampled = 1U << 0U,
    kColorTarget = 1U << 1U,
    kDepthTarget = 1U << 2U,
};

// Граней у кубической текстуры: +X, -X, +Y, -Y, +Z, -Z, как во всех API.
inline constexpr int kCubeFaces = 6;

struct TextureDesc {
    int width = 1;
    int height = 1;
    Format format = Format::Rgba8;
    unsigned usage = kSampled;
    // Полная цепочка мипов (до 1 x 1).
    bool mipmaps = false;
    // Мипы уже в пикселях: все уровни подряд, от полного размера до 1 x 1.
    // Иначе в пикселях только первый уровень, а остальные строит устройство
    // (сжатые форматы так не умеют: у них мипы всегда готовые).
    bool mipsInPixels = false;
    // Кубическая: kCubeFaces квадратных граней width x width.
    bool cube = false;
    // Объёмная (3D): depth слоёв width x height подряд, без мипов. Её читают
    // шейдеры (таблица цветокоррекции), а цель рисования - по слою за проход
    // (сетка тумана).
    bool volume = false;
    // Массив: depth слоёв width x height, у каждого свои мипы. Шейдеры
    // читают его как sampler2DArray, цель рисования - по слою за проход;
    // pixels при создании - первые мипы слоёв подряд, без сжатия.
    bool array = false;
    int depth = 1;
};

// Прямоугольник первого мипа одного слоя текстуры (у массива - слой layer):
// x и y - от левого верхнего угла, как строки пикселей в createTexture.
struct TextureRegion {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    int layer = 0;
};

// Область целиком внутри текстуры и не пуста.
constexpr bool regionInside(const TextureDesc& desc, const TextureRegion& region)
{
    const int layers = desc.array ? desc.depth : 1;

    return region.x >= 0 && region.y >= 0 && region.width > 0 && region.height > 0
           && region.x + region.width <= desc.width && region.y + region.height <= desc.height && region.layer >= 0
           && region.layer < layers;
}

// Текстура вида a подходит на место текстуры вида b: тот же размер, формат,
// назначение и мипы (повторно используемые текстуры графа и истории).
constexpr bool sameTextureKind(const TextureDesc& a, const TextureDesc& b)
{
    return a.width == b.width && a.height == b.height && a.format == b.format && a.usage == b.usage
           && a.mipmaps == b.mipmaps && a.cube == b.cube && a.volume == b.volume && a.array == b.array
           && a.depth == b.depth;
}

// Сколько мипов у текстуры: 1 без мипмапов, иначе до 1 x 1.
constexpr int mipLevelCount(const TextureDesc& desc)
{
    if (!desc.mipmaps) {
        return 1;
    }
    int levels = 1;
    for (int size = desc.width > desc.height ? desc.width : desc.height; size > 1; size /= 2) {
        ++levels;
    }

    return levels;
}

// Сторона мипа level: не меньше 1.
constexpr int mipSize(int size, int level)
{
    const int scaled = size >> level;

    return scaled > 0 ? scaled : 1;
}

// Байт на пиксель несжатого формата или на блок 4 x 4 сжатого.
constexpr std::size_t formatUnitBytes(Format format)
{
    switch (format) {
    case Format::Rgba8:
    case Format::Rgba8Srgb:
    case Format::R32Float:
    case Format::R32Uint:
    case Format::Rg16Float:
    case Format::Depth24Stencil8:
    case Format::Depth32Float: return 4;
    case Format::Rgba16Float: return 8;
    case Format::Rgba32Uint: return 16;
    case Format::R8: return 1;
    case Format::R16: return 2;
    case Format::Bc7:
    case Format::Bc7Srgb:
    case Format::Bc5: return 16;
    case Format::Bc4: return 8;
    case Format::None: break;
    }

    return 0;
}

// Размер одного мипа width x height в байтах, плотно.
constexpr std::size_t levelByteSize(Format format, int width, int height)
{
    if (isBlockFormat(format)) {
        const auto blocks = [](int size) {
            return static_cast<std::size_t>((size + kBlockSize - 1) / kBlockSize);
        };

        return blocks(width) * blocks(height) * formatUnitBytes(format);
    }

    return static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * formatUnitBytes(format);
}

// Начальное состояние новой текстуры: цель, если она для рисования, иначе
// чтение в шейдере.
constexpr ResourceState initialState(const TextureDesc& desc)
{
    if ((desc.usage & kColorTarget) != 0U) {
        return ResourceState::ColorTarget;
    }
    if ((desc.usage & kDepthTarget) != 0U) {
        return ResourceState::DepthTarget;
    }

    return ResourceState::ShaderRead;
}

// Текстура в видеопамяти. Размер и формат неизменны: другой размер - новая
// текстура. Состояние меняет только CommandList::transition.
class Texture {
public:
    explicit Texture(const TextureDesc& desc)
        : m_desc(desc)
        , m_state(initialState(desc))
    {
    }

    virtual ~Texture() = default;

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    const TextureDesc& desc() const
    {
        return m_desc;
    }

    ResourceState state() const
    {
        return m_state;
    }

protected:
    // Задний буфер окна меняет размер вместе с окном, остальные текстуры нет.
    void setSize(int width, int height)
    {
        m_desc.width = width;
        m_desc.height = height;
    }

private:
    friend class CommandList;

    TextureDesc m_desc;
    ResourceState m_state;
};

struct SamplerDesc {
    Filter filter = Filter::Linear;
    Wrap wrap = Wrap::Repeat;
    // Читать ли мипмапы текстуры, если они есть.
    bool mipmaps = true;
    // Сравнение глубины: текстура глубины читается в шейдере как
    // sampler2DShadow, результат - доля отсчётов, чья глубина не меньше
    // заданной (с Linear - по четырём соседним текселям).
    bool compare = false;
};

// Как читать текстуру в шейдере. Отдельно от текстуры, как в Vulkan и D3D12.
class Sampler {
public:
    explicit Sampler(const SamplerDesc& desc)
        : m_desc(desc)
    {
    }

    virtual ~Sampler() = default;

    Sampler(const Sampler&) = delete;
    Sampler& operator=(const Sampler&) = delete;

    const SamplerDesc& desc() const
    {
        return m_desc;
    }

private:
    SamplerDesc m_desc;
};

} // namespace yqlora::rhi
