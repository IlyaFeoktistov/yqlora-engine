#include "yqlora/render/FrameExtract.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/foliage/Foliage.hpp"
#include "yqlora/foliage/FoliageSystem.hpp"
#include "yqlora/render/FrameMaterials.hpp"
#include "yqlora/render/ImpostorData.hpp"
#include "yqlora/render/ImpostorIndex.hpp"
#include "yqlora/render/MeshLevels.hpp"
#include "yqlora/render/Prepare.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <limits>
#include <memory>
#include <vector>

namespace yqlora {

namespace {

// Экземпляры одного меша на одном уровне детализации: для видов или для теней.
struct InstanceList {
    std::vector<MeshInstance> instances;
    Bounds bounds{Vec3(std::numeric_limits<float>::max()), Vec3(std::numeric_limits<float>::lowest())};

    void add(const Mat4& world, const Bounds& itemBounds, float fade)
    {
        MeshInstance instance = meshInstance(world);
        // 1 - у экземпляра нет своего растворения (MeshInstance::tint).
        instance.tint.w = fade != 0.0f ? fade : 1.0f;
        instances.push_back(instance);
        bounds = {glm::min(bounds.min, itemBounds.min), glm::max(bounds.max, itemBounds.max)};
    }
};

// Меш вида, всё, что нужно на кадр: данные, импостер и списки по уровням.
struct PartFrame {
    const FoliageParts::Mesh* part = nullptr;
    LoadedData<MeshData> mesh{};
    const ImpostorData* impostor = nullptr;
    // По уровням: [уровень][0 - виды, 1 - тени].
    std::vector<std::array<InstanceList, 2>> lists;
};

} // namespace

void extractFoliage(
    const Scene& scene,
    FrameMaterials& materials,
    const CameraData* viewer,
    float lodDistanceScale,
    FrameData& frame
)
{
    const FoliageSystem* system = scene.system<FoliageSystem>();
    if (!system) {
        return;
    }
    ResourceCache& resources = scene.services().resources();
    const RenderSystem* render = scene.system<RenderSystem>();
    const LoadedData<MeshData> quad = resources.get<MeshData>(builtin::kPlaneMesh);
    for (const Foliage* foliage : scene.components<Foliage>()) {
        const auto* node = dynamic_cast<const Node3D*>(foliage->owner());
        const FoliageData* data = foliage->current();
        if (!foliage->activeAndEnabled() || !node || !data || data->instances.empty()) {
            continue;
        }
        // Части каждого вида и их списки на этот кадр.
        std::vector<std::vector<PartFrame>> kinds(data->kinds.size());
        for (std::size_t k = 0; k < data->kinds.size(); ++k) {
            for (const FoliageParts::Mesh& part : system->parts(data->kinds[k].prefab.id).meshes) {
                PartFrame
                    entry{.part = &part, .mesh = resources.get<MeshData>(part.mesh), .impostor = nullptr, .lists = {}};
                if (!entry.mesh || !entry.mesh.data->skin.empty()) {
                    continue;
                }
                if (render && viewer && quad) {
                    if (const ResourceId id = render->impostors().find(resources, part.mesh); id != 0) {
                        entry.impostor = resources.get<ImpostorData>(id).data;
                    }
                }
                entry.lists.resize(impostorLevel(*entry.mesh.data) + 1);
                kinds[k].push_back(std::move(entry));
            }
        }

        const Mat4& nodeWorld = node->worldMatrix();
        for (const FoliageInstance& instance : data->instances) {
            const FoliageKind& kind = data->kinds[instance.kind];
            const Mat4 placed = glm::scale(
                glm::translate(nodeWorld, instance.position) * glm::mat4_cast(instance.rotation),
                Vec3(instance.scale)
            );
            if (viewer && kind.maxDistance > 0.0f
                && glm::length(Vec3(placed[3]) - viewer->position) > kind.maxDistance) {
                continue;
            }
            for (PartFrame& entry : kinds[instance.kind]) {
                const MeshData& mesh = *entry.mesh.data;
                const Mat4 world = placed * entry.part->local;
                const Bounds bounds = transformBounds(mesh.bounds, world);
                const float impostorScreen = entry.impostor ? entry.impostor->screenSize : 0.0f;
                LevelChoice views;
                LevelChoice shadows;
                if (viewer) {
                    const float share = screenShare(bounds, *viewer) * lodDistanceScale;
                    views = chooseLevels(mesh, share, kind.lodBias, impostorScreen);
                    shadows = chooseLevels(mesh, share, kind.lodBias + 1, impostorScreen);
                }
                const auto add = [&](const LevelChoice& choice, std::size_t target) {
                    if (choice.blend > 0.0f && choice.next != choice.level) {
                        entry.lists[choice.level][target].add(world, bounds, -choice.blend);
                        entry.lists[choice.next][target].add(world, bounds, choice.blend);
                    } else {
                        entry.lists[choice.level][target].add(world, bounds, 0.0f);
                    }
                };
                add(views, 0);
                if (kind.castShadows && entry.part->castShadows) {
                    add(shadows, 1);
                }
            }
        }

        // Элемент на меш, уровень и подмеш; у импостера - один квадрат.
        for (std::size_t k = 0; k < kinds.size(); ++k) {
            for (PartFrame& entry : kinds[k]) {
                const MeshData& mesh = *entry.mesh.data;
                const std::size_t impostorAt = impostorLevel(mesh);
                for (std::size_t level = 0; level < entry.lists.size(); ++level) {
                    for (std::size_t target = 0; target < 2; ++target) {
                        InstanceList& list = entry.lists[level][target];
                        if (list.instances.empty()) {
                            continue;
                        }
                        const bool shadow = target == 1;
                        auto shared = std::make_shared<const std::vector<MeshInstance>>(std::move(list.instances));
                        DrawItem base{
                            .bounds = list.bounds,
                            .layer = node->layer(),
                            .node = node->id(),
                            .castShadows = shadow,
                            .receiveShadows = entry.part->receiveShadows,
                            .instances = shared.get(),
                            .shadowOnly = shadow,
                        };
                        base.frameInstances = shared;
                        if (level == impostorAt) {
                            if (!entry.impostor || !quad) {
                                continue;
                            }
                            base.mesh = quad.data;
                            base.meshId = builtin::kPlaneMesh;
                            base.meshRevision = quad.revision;
                            base.indexCount = static_cast<std::uint32_t>(quad.data->indices.size());
                            base.material = materials.surface(entry.impostor->material);
                            frame.drawItems.push_back(base);
                            continue;
                        }
                        for (std::size_t slot = 0; slot < mesh.submeshes.size(); ++slot) {
                            const IndexRange range = levelRange(mesh, level, slot);
                            if (range.indexCount == 0) {
                                continue;
                            }
                            DrawItem item = base;
                            item.mesh = entry.mesh.data;
                            item.meshId = entry.part->mesh;
                            item.meshRevision = entry.mesh.revision;
                            item.firstIndex = range.firstIndex;
                            item.indexCount = range.indexCount;
                            item.material = materials.surface(
                                slot < entry.part->materials.size() ? entry.part->materials[slot] : ResourceId{0}
                            );
                            item.slot = static_cast<std::uint32_t>(slot);
                            frame.drawItems.push_back(item);
                        }
                    }
                }
            }
        }
    }
}

} // namespace yqlora
