#pragma once

#include "yqlora/debug/DebugChannels.hpp"
#include "yqlora/math/Math.hpp"

namespace yqlora {

// Что окно просит нарисовать отладкой: каналы и где стоит его камера.
// Вокруг неё системы рисуют то, что есть во всём мире (поле ветра).
struct DebugRequest {
    const DebugChannels& channels;
    Vec3 viewer{0.0f};
};

} // namespace yqlora
