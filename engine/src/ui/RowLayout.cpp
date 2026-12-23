#include "yqlora/ui/RowLayout.hpp"

#include <cstddef>

namespace yqlora {

std::vector<float> distributeRow(std::span<const RowPart> parts, float available)
{
    std::vector<float> sizes;
    std::vector<char> flexible;
    float space = available;
    for (const RowPart& part : parts) {
        sizes.push_back(part.minimum);
        flexible.push_back(part.expand && part.ratio > 0.0f);
        if (!flexible.back()) {
            space -= part.minimum;
        }
    }
    // Часть, которой доля меньше её минимума, остаётся минимальной, а место
    // заново делят остальные. Доли остальных от этого только меньше, поэтому
    // такие части можно снимать все сразу.
    for (;;) {
        float ratioTotal = 0.0f;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            if (flexible[i]) {
                ratioTotal += parts[i].ratio;
            }
        }
        if (ratioTotal <= 0.0f) {
            break;
        }
        bool clamped = false;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            if (flexible[i] && space * parts[i].ratio / ratioTotal < parts[i].minimum) {
                flexible[i] = 0;
                space -= parts[i].minimum;
                clamped = true;
            }
        }
        if (clamped) {
            continue;
        }
        for (std::size_t i = 0; i < parts.size(); ++i) {
            if (flexible[i]) {
                sizes[i] = space * parts[i].ratio / ratioTotal;
            }
        }
        break;
    }

    return sizes;
}

} // namespace yqlora
