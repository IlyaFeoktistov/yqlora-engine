#pragma once

#include "yqlora/rhi/RhiTypes.hpp"

namespace yqlora {

// Форматы целей кадра. Виды рисуются в HDR-цель, проход вывода переводит её
// в итоговую цель: окно или RenderTarget. Итоговая цель - в форматах окна,
// поэтому одни конвейеры рисуют и туда, и туда. Глубина сцены - своя
// текстура формата глубины окна: её проверяют и проходы владельцев видов,
// рисуя в итоговую цель.
inline constexpr rhi::Format kHdrColorFormat = rhi::Format::Rgba16Float;
inline constexpr rhi::Format kOutputColorFormat = rhi::kBackBufferColorFormat;
inline constexpr rhi::Format kDepthFormat = rhi::kBackBufferDepthFormat;

} // namespace yqlora
