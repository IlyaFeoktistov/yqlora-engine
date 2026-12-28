#include "yqlora/render/FrameExtract.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/render/Decal.hpp"
#include "yqlora/render/FrameMaterials.hpp"
#include "yqlora/render/Prepare.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Коробка декали в своих осях: -0.5..0.5 по каждой.
constexpr Bounds kUnitBox{.min = Vec3(-0.5f), .max = Vec3(0.5f)};
// Тоньше этого коробка не бывает: обратная матрица вырожденной не нужна.
constexpr float kMinDecalSize = 0.001f;

bool touches(const Bounds& a, const Bounds& b)
{
    return glm::all(glm::lessThanEqual(a.min, b.max)) && glm::all(glm::lessThanEqual(b.min, a.max));
}

float volumeOf(const Bounds& bounds)
{
    const Vec3 size = bounds.max - bounds.min;

    return size.x * size.y * size.z;
}

} // namespace

std::vector<DecalData> extractDecals(const RenderSystem& render, FrameMaterials& materials, const Vec3& camera)
{
    struct Candidate {
        DecalData data;
        float distance = 0.0f;
    };
    std::vector<Candidate> candidates;
    for (const Decal* decal : render.decals()) {
        const auto* node = dynamic_cast<const Node3D*>(decal->owner());
        if (!node || !decal->enabled() || !node->activeInHierarchy() || decal->opacity <= 0.0f) {
            continue;
        }
        const std::optional<std::size_t> material = materials.decal(decal->material.id);
        if (!material) {
            continue;
        }
        const Mat4 box = node->worldMatrix() * glm::scale(Mat4(1.0f), glm::max(decal->size, Vec3(kMinDecalSize)));
        candidates.push_back({
            .data =
                {
                    .worldToDecal = glm::inverse(box),
                    .bounds = transformBounds(kUnitBox, box),
                    .material = *material,
                    .opacity = std::min(decal->opacity, 1.0f),
                    .angleFade = std::clamp(decal->angleFade, 0.0f, 1.0f),
                    .priority = decal->priority,
                    .layers = decal->layers,
                },
            .distance = glm::length(node->worldPosition() - camera),
        });
    }
    if (candidates.size() > kMaxFrameDecals) {
        if (render.takeReport(RenderReport::DecalLimit)) {
            log::warn(
                "More than {} decals in the frame: the farthest and least important are skipped",
                kMaxFrameDecals
            );
        }
        std::ranges::stable_sort(candidates, [](const Candidate& a, const Candidate& b) {
            return a.data.priority != b.data.priority ? a.data.priority > b.data.priority : a.distance < b.distance;
        });
        candidates.resize(kMaxFrameDecals);
    }
    std::vector<DecalData> decals;
    decals.reserve(candidates.size());
    for (Candidate& candidate : candidates) {
        decals.push_back(candidate.data);
    }

    return decals;
}

void assignDecals(FrameData& frame)
{
    frame.decalLists.clear();
    if (frame.decals.empty()) {
        return;
    }
    // Порядок наложения: меньший приоритет раньше, поверх него - больший; при
    // равном большая коробка раньше, мелкая (след пули на пятне) поверх.
    std::vector<std::uint16_t> order(frame.decals.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        order[i] = static_cast<std::uint16_t>(i);
    }
    std::ranges::stable_sort(order, [&](std::uint16_t a, std::uint16_t b) {
        const DecalData& first = frame.decals[a];
        const DecalData& second = frame.decals[b];
        if (first.priority != second.priority) {
            return first.priority < second.priority;
        }

        return volumeOf(first.bounds) > volumeOf(second.bounds);
    });
    std::vector<std::uint16_t> found;
    for (DrawItem& item : frame.drawItems) {
        found.clear();
        for (const std::uint16_t index : order) {
            const DecalData& decal = frame.decals[index];
            if (inMask(decal.layers, item.layer) && touches(decal.bounds, item.bounds)) {
                found.push_back(index);
            }
        }
        // Больше, чем берёт подмеш: остаются последние - самые важные.
        const std::size_t skipped = found.size() > kMaxDecalsPerItem ? found.size() - kMaxDecalsPerItem : 0;
        item.decalOffset = static_cast<std::uint32_t>(frame.decalLists.size());
        item.decalCount = static_cast<std::uint32_t>(found.size() - skipped);
        frame.decalLists
            .insert(frame.decalLists.end(), found.begin() + static_cast<std::ptrdiff_t>(skipped), found.end());
    }
}

} // namespace yqlora
