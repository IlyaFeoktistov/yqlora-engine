#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace yqlora::rhi {

// Только форматы, которыми рендерер пользуется сейчас; новые добавляются вместе
// с тем, кому они нужны.
enum class Format {
    None, // нет вложения: проход без глубины
    Rgba8,
    Rgba8Srgb,
    Rgba16Float, // линейный HDR-цвет кадра
    Rg16Float,   // векторы движения: сдвиг пикселя с прошлого кадра
    R8,
    // Одно 16-битное число без знака, читается как 0..1: карты высот.
    R16,
    // Одно число полной точности: экспозиция вида.
    R32Float,
    // Целые без знака, читаются в шейдере как есть (usampler2D, texelFetch,
    // только ближайший фильтр): номера и упакованные данные.
    R32Uint,
    Rgba32Uint,
    Depth24Stencil8,
    Depth32Float, // глубина без трафарета, которую читает шейдер: карты теней
    // Сжатые блоками 4 x 4 текстуры из файлов (DeviceLimits говорит, умеет ли
    // их устройство): цвет и данные RGBA, карты нормалей RG, один канал R.
    Bc7,
    Bc7Srgb,
    Bc5,
    Bc4,
};

// Формат сжат блоками 4 x 4: только для чтения в шейдере, мипы готовые.
constexpr bool isBlockFormat(Format format)
{
    return format == Format::Bc7 || format == Format::Bc7Srgb || format == Format::Bc5 || format == Format::Bc4;
}

// Чтение в шейдере переводит цвет из sRGB в линейный.
constexpr bool isSrgbFormat(Format format)
{
    return format == Format::Rgba8Srgb || format == Format::Bc7Srgb;
}

// Сторона блока сжатых форматов в пикселях.
inline constexpr int kBlockSize = 4;

// Формат глубины (вложение глубины прохода), а не цвета.
constexpr bool isDepthFormat(Format format)
{
    return format == Format::Depth24Stencil8 || format == Format::Depth32Float;
}

// Форматы заднего буфера окна у любого устройства (Device::backBuffer):
// конвейеры, которые рисуют в окно, рисуют и в цели этих форматов.
inline constexpr Format kBackBufferColorFormat = Format::Rgba8;
inline constexpr Format kBackBufferDepthFormat = Format::Depth24Stencil8;

// Состояние текстуры. Смена - явная команда CommandList::transition: OpenGL её
// пропускает, Vulkan и D3D12 превращают в барьер.
enum class ResourceState {
    ColorTarget,
    DepthTarget,
    ShaderRead,
    Present,
};

enum class Filter {
    Linear,
    Nearest,
};

enum class Wrap {
    Repeat,
    Clamp,
    Mirror,
};

// Что делать с вложением в начале прохода.
enum class LoadOp {
    Clear,
    Load,
};

// Когда фрагмент проходит тест глубины: его глубина меньше записанной или
// не больше неё. LessEqual нужен тому, что рисуется ровно на дальней
// плоскости (небо на глубине 1 после очистки в 1).
enum class CompareOp {
    Less,
    LessEqual,
};

enum class CullMode {
    None,
    Back,
};

enum class BlendMode {
    Opaque,
    // Цвет src * a + dst * (1 - a), альфа a + dst.a * (1 - a): поверх
    // непрозрачного альфа остаётся 1, и картинку, показанную интерфейсом
    // редактора со смешиванием, не видно насквозь.
    Alpha,
    // Цвет src * a + dst, альфа dst: свет складывается (огонь, искры), и
    // порядок рисования не важен.
    Additive,
};

// Как вершины складываются в примитивы: по три в треугольник или по две в
// отрезок толщиной в пиксель.
enum class Topology {
    Triangles,
    Lines,
};

// Вызовы рисования и треугольники (у конвейеров с Topology::Triangles), с
// экземплярами.
struct DrawCounters {
    std::uint64_t drawCalls = 0;
    std::uint64_t triangles = 0;

    bool operator==(const DrawCounters&) const = default;
};

// Время видеокарты одной зоны (CommandList::beginGpuZone) в миллисекундах;
// depth - вложенность (0 - верхняя).
struct GpuZoneTime {
    std::string name;
    float milliseconds = 0.0f;
    int depth = 0;
};

// Ограничения устройства, которые нужны рендереру.
struct DeviceLimits {
    // Смещение uniform-буфера в setUniformBuffer кратно этому числу.
    std::size_t uniformOffsetAlignment = 256;
    // Устройство читает Format::Bc7 и Bc7Srgb (BPTC).
    bool bc7 = false;
    // Устройство читает Format::Bc5 и Bc4 (RGTC).
    bool bc4bc5 = false;
    // Текстур, которые читает одна стадия шейдера.
    std::size_t shaderTextures = 32;
};

// Ближайшее сверху кратное alignment (степень двойки не требуется).
constexpr std::size_t alignUp(std::size_t value, std::size_t alignment)
{
    return (value + alignment - 1) / alignment * alignment;
}

} // namespace yqlora::rhi
