#include "yqlora/render/FrameExtract.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/render/FrameMaterials.hpp"
#include "yqlora/render/ImpostorData.hpp"
#include "yqlora/render/ImpostorIndex.hpp"
#include "yqlora/render/MeshLevels.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/render/MeshSkin.hpp"
#include "yqlora/render/Prepare.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/render/SkinData.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

namespace yqlora {

namespace {

// Матрицы костей меша node со скином skin в frame.skinMatrices и границы
// меша по ним; false - меш рисуется неподвижным (скина нет или он не годится).
// Вершина - выпуклая смесь своих костей, поэтому меш внутри объединения
// границ, перенесённых каждой костью: эти границы и отсекают его.
bool extractSkin(
    const Scene& scene,
    const Node3D& node,
    const MeshData& mesh,
    const MeshSkin* skin,
    FrameData& frame,
    std::uint32_t& offset,
    std::uint32_t& count,
    Bounds& bounds
)
{
    const SkinData* data = skin ? scene.services().resources().find<SkinData>(skin->skin.id) : nullptr;
    if (!data || mesh.skin.size() != mesh.vertices.size() || data->inverseBindMatrices.empty()) {
        return false;
    }
    const std::size_t bones = std::min(data->inverseBindMatrices.size(), kMaxSkinBones);
    const Mat4 toMesh = glm::inverse(node.worldMatrix());
    offset = static_cast<std::uint32_t>(frame.skinMatrices.size());
    count = static_cast<std::uint32_t>(bones);
    bool first = true;
    for (std::size_t i = 0; i < bones; ++i) {
        // Кость, которой нет в сцене, стоит в позе привязки: её матрица - единичная.
        const auto* bone = i < skin->bones.size() ? dynamic_cast<const Node3D*>(scene.find(skin->bones[i])) : nullptr;
        const Mat4 matrix = bone ? toMesh * bone->worldMatrix() * data->inverseBindMatrices[i] : Mat4(1.0f);
        frame.skinMatrices.push_back(matrix);
        const Bounds moved = transformBounds(mesh.bounds, node.worldMatrix() * matrix);
        bounds = first ? moved : Bounds{glm::min(bounds.min, moved.min), glm::max(bounds.max, moved.max)};
        first = false;
    }

    return true;
}

} // namespace

void extractDrawItems(
    const Scene& scene,
    FrameMaterials& materials,
    const CameraData* viewer,
    float lodDistanceScale,
    FrameData& frame
)
{
    ResourceCache& resources = scene.services().resources();
    const RenderSystem* render = scene.system<RenderSystem>();
    const LoadedData<MeshData> quad = resources.get<MeshData>(builtin::kPlaneMesh);
    for (const MeshRenderer* renderer : scene.components<MeshRenderer>()) {
        if (!renderer->activeAndEnabled()) {
            continue;
        }
        const auto* node = dynamic_cast<const Node3D*>(renderer->owner());
        const ResourceId meshId = renderer->drawnMesh().id;
        const LoadedData<MeshData> mesh = resources.get<MeshData>(meshId);
        if (!node || !mesh) {
            continue;
        }
        Bounds bounds = transformBounds(mesh.data->bounds, node->worldMatrix());
        std::uint32_t skinOffset = 0;
        std::uint32_t skinCount = 0;
        if (!mesh.data->skin.empty()) {
            const auto* skin = node->getComponent<MeshSkin>();
            extractSkin(scene, *node, *mesh.data, skin, frame, skinOffset, skinCount, bounds);
        }
        // Импостер - последний уровень, у неподвижного меша модели с ним.
        const ImpostorData* impostor = nullptr;
        if (render && viewer && quad && skinCount == 0) {
            if (const ResourceId id = render->impostors().find(resources, meshId); id != 0) {
                impostor = resources.get<ImpostorData>(id).data;
            }
        }
        const float impostorScreen = impostor ? impostor->screenSize : 0.0f;
        LevelChoice views;
        LevelChoice shadows;
        if ((!mesh.data->lods.empty() || impostor) && viewer) {
            const float share = screenShare(bounds, *viewer) * lodDistanceScale;
            views = chooseLevels(*mesh.data, share, renderer->lodBias, impostorScreen);
            shadows = chooseLevels(*mesh.data, share, renderer->lodBias + 1, impostorScreen);
        }
        const std::size_t impostorAt = impostorLevel(*mesh.data);
        // Квадрат импостера с его материалом - один на меш, у первого слота.
        const auto addImpostor = [&](DrawItem base, float fade) {
            base.mesh = quad.data;
            base.meshId = builtin::kPlaneMesh;
            base.meshRevision = quad.revision;
            base.firstIndex = 0;
            base.indexCount = static_cast<std::uint32_t>(quad.data->indices.size());
            base.material = materials.surface(impostor->material);
            base.overrides = DrawItem::kNoOverrides;
            base.lodFade = fade;
            frame.drawItems.push_back(base);
        };
        // Тени своими элементами - только когда их уровни другие.
        const bool ownShadows = renderer->castShadows && shadows != views;
        for (std::size_t slot = 0; slot < mesh.data->submeshes.size(); ++slot) {
            DrawItem item{
                .mesh = mesh.data,
                .meshId = meshId,
                .meshRevision = mesh.revision,
                .world = node->worldMatrix(),
                .bounds = bounds,
                .material = materials.surface(renderer->material(slot).id),
                .layer = node->layer(),
                .node = node->id(),
                .teleports = node->teleportsInHierarchy(),
                .castShadows = renderer->castShadows && !ownShadows,
                .receiveShadows = renderer->receiveShadows,
                .skinOffset = skinOffset,
                .skinCount = skinCount,
                .slot = static_cast<std::uint32_t>(slot),
            };
            if (const MaterialOverrides* overrides = renderer->findOverrides(slot)) {
                item.overrides = materials.addOverrides(item.material, *overrides);
            }
            // Уровень level, а в полосе растворения ещё и next: level
            // растворяется в пикселях с порогом ниже blend, next проявляется в них.
            const auto addLevels = [&](DrawItem base, const LevelChoice& choice) {
                const auto add = [&](std::size_t level, float fade) {
                    if (level == impostorAt) {
                        if (slot == 0) {
                            addImpostor(base, fade);
                        }

                        return;
                    }
                    const IndexRange range = levelRange(*mesh.data, level, slot);
                    if (range.indexCount == 0) {
                        return;
                    }
                    base.firstIndex = range.firstIndex;
                    base.indexCount = range.indexCount;
                    base.lodFade = fade;
                    frame.drawItems.push_back(base);
                };
                if (choice.blend > 0.0f && choice.next != choice.level) {
                    add(choice.level, -choice.blend);
                    add(choice.next, choice.blend);
                } else {
                    add(choice.level, 0.0f);
                }
            };
            addLevels(item, views);
            if (ownShadows) {
                item.castShadows = true;
                item.shadowOnly = true;
                addLevels(item, shadows);
            }
        }
    }
}

} // namespace yqlora
