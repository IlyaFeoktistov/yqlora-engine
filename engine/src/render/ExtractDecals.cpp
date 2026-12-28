#include "yqlora/render/FrameExtract.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/render/Decal.hpp"
#include "yqlora/render/DecalSystem.hpp"
#include "yqlora/render/FrameMaterials.hpp"
#include "yqlora/render/Prepare.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Коробка декали в своих осях: -0.5..0.5 по каждой.
constexpr Bounds kUnitBox{.min = Vec3(-0.5f), .max = Vec3(0.5f)};

} // namespace

std::vector<DecalData> extractDecals(
    const RenderSystem& render,
    const DecalSystem* pool,
    FrameMaterials& materials,
    const Vec3& camera
)
{
    struct Candidate {
        DecalData data;
        float distance = 0.0f;
    };
    std::vector<Candidate> candidates;
    // box - коробка декали в мире: оси -0.5..0.5, растянутые на её размер.
    const auto add =
        [&](ResourceId id, const Mat4& box, float opacity, float angleFade, int priority, LayerMask layers) {
            const std::optional<std::size_t> material = materials.decal(id);
            if (!material || opacity <= 0.0f) {
                return;
            }
            candidates.push_back({
                .data =
                    {
                        .worldToDecal = glm::inverse(box),
                        .bounds = transformBounds(kUnitBox, box),
                        .material = *material,
                        .opacity = std::min(opacity, 1.0f),
                        .angleFade = std::clamp(angleFade, 0.0f, 1.0f),
                        .priority = priority,
                        .layers = layers,
                    },
                .distance = glm::length(Vec3(box[3]) - camera),
            });
        };
    for (const Decal* decal : render.decals()) {
        const auto* node = dynamic_cast<const Node3D*>(decal->owner());
        if (!node || !decal->enabled() || !node->activeInHierarchy()) {
            continue;
        }
        const Mat4 box = node->worldMatrix() * glm::scale(Mat4(1.0f), glm::max(decal->size, Vec3(kMinDecalSize)));
        add(decal->material.id,
            box,
            decal->opacity * decal->fadeFactor(),
            decal->angleFade,
            decal->priority,
            decal->layers);
    }
    if (pool) {
        for (const DecalSystem::Pooled& decal : pool->pooled()) {
            Mat4 box = decal.box;
            if (decal.attached != 0) {
                const auto* node = dynamic_cast<const Node3D*>(render.scene().find(decal.attached));
                if (!node || !node->activeInHierarchy()) {
                    continue;
                }
                box = node->worldMatrix() * box;
            }
            add(decal.material.id, box, visibilityOf(decal), decal.angleFade, decal.priority, decal.layers);
        }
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

} // namespace yqlora
