#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/render/PostProcess.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace yqlora {

struct ColorLutData;

// Узлов таблицы цветокоррекции по каждой оси.
inline constexpr int kGradingLutSize = 32;

// Цвет после цветокоррекции settings (и таблицы cube, если она есть) для
// цвета картинки после тональной компрессии в кодировке sRGB. Баланс
// белого, экспозиция, контраст, насыщенность и оттенок считаются в
// линейном свете, кривая и файл .cube - в кодировке, как их рисуют в
// программах цветокоррекции. При значениях по умолчанию - тот же цвет.
YQLORA_API Vec3 gradeColor(const ColorGrading& settings, const ColorLutData* cube, const Vec3& encoded);

// Таблица size^3 по gradeColor: узлы по возрастанию красного, затем
// зелёного, затем синего; в альфе 1.
YQLORA_API std::vector<Vec4> bakeColorGrading(
    const ColorGrading& settings,
    const ColorLutData* cube,
    int size = kGradingLutSize
);

} // namespace yqlora

namespace yqlora {

struct FrameColorLut;

namespace rhi {
class Device;
class Texture;
} // namespace rhi

// Таблица цветокоррекции в видеопамяти (3D, kGradingLutSize^3): запекается
// заново, только когда меняются настройки или таблица .cube. Без
// цветокоррекции - таблица 2^3, которая цвета не меняет.
class YQLORA_API GradingLutTexture {
public:
    explicit GradingLutTexture(rhi::Device& device);
    ~GradingLutTexture();

    const rhi::Texture& texture(const ColorGrading& settings, const FrameColorLut& cube);

    // Таблица, которая цвета не меняет.
    const rhi::Texture& identity() const
    {
        return *m_identity;
    }

private:
    rhi::Device& m_device;
    std::unique_ptr<rhi::Texture> m_identity;
    std::unique_ptr<rhi::Texture> m_texture;
    ColorGrading m_settings{};
    ResourceId m_cubeId = 0;
    std::uint64_t m_cubeRevision = 0;
};

} // namespace yqlora
