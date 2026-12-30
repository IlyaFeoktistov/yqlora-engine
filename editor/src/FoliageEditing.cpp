#include "yqlora/editor/FoliageEditing.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/Command.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ImpostorBaking.hpp"
#include "yqlora/editor/Picking.hpp"
#include "yqlora/editor/ProjectFiles.hpp"
#include "yqlora/editor/ResourceInspection.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/foliage/Foliage.hpp"
#include "yqlora/foliage/FoliageFile.hpp"
#include "yqlora/foliage/FoliageSystem.hpp"
#include "yqlora/model/ModelData.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/resource/ResourceDatabase.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/Transform3D.hpp"

#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <set>

namespace yqlora::editor {

namespace {

// Больше стольких попыток поставить экземпляр за мазок не делается:
// широкая кисть с большой плотностью заполняется за несколько кадров, а не
// замирает на одном.
constexpr int kMaxPlantAttempts = 64;
// Нормаль ближе к вертикали, чем этот косинус, - оси круга строятся от
// оси X, а не от вертикали.
constexpr float kVerticalNormal = 0.99f;
constexpr Vec3 kSideAxis{1.0f, 0.0f, 0.0f};

// Штрих кисти: разница экземпляров одного файла.
class FoliageStrokeCommand final : public Command {
public:
    explicit FoliageStrokeCommand(FoliageChange change)
        : m_change(std::move(change))
    {
    }

    bool apply(EditorSession& session) override
    {
        return session.foliageEditing().applyChange(m_change, true);
    }

    void revert(EditorSession& session) override
    {
        session.foliageEditing().applyChange(m_change, false);
    }

    // Ресурс, а не сцена: отмена работает и после Stop.
    bool changesScene() const override
    {
        return false;
    }

private:
    FoliageChange m_change;
};

// Поворот узла в мире без масштаба.
Quat worldRotation(const Node3D& node)
{
    const Mat3 axes(node.worldMatrix());

    return glm::quat_cast(Mat3(glm::normalize(axes[0]), glm::normalize(axes[1]), glm::normalize(axes[2])));
}

} // namespace

std::pair<Vec3, Vec3> foliageBrushAxes(const Vec3& normal)
{
    const Vec3 side = std::abs(normal.y) < kVerticalNormal ? math::kWorldUp : kSideAxis;
    const Vec3 tangent = glm::normalize(glm::cross(normal, side));

    return {tangent, glm::cross(normal, tangent)};
}

FoliageChange foliageChange(
    ResourceId resource,
    const std::vector<FoliageInstance>& before,
    const std::vector<FoliageInstance>& after
)
{
    FoliageChange change{.resource = resource};
    std::size_t kept = 0;
    for (std::size_t index = 0; index < before.size(); ++index) {
        if (kept < after.size() && before[index] == after[kept]) {
            ++kept;
        } else {
            change.removed.emplace_back(index, before[index]);
        }
    }
    change.added.assign(after.begin() + static_cast<std::ptrdiff_t>(kept), after.end());

    return change;
}

void applyFoliageChange(std::vector<FoliageInstance>& instances, const FoliageChange& change, bool forward)
{
    if (forward) {
        for (auto removed = change.removed.rbegin(); removed != change.removed.rend(); ++removed) {
            if (removed->first < instances.size()) {
                instances.erase(instances.begin() + static_cast<std::ptrdiff_t>(removed->first));
            }
        }
        instances.insert(instances.end(), change.added.begin(), change.added.end());

        return;
    }
    instances.resize(instances.size() - std::min(change.added.size(), instances.size()));
    for (const auto& [index, instance] : change.removed) {
        instances.insert(instances.begin() + static_cast<std::ptrdiff_t>(std::min(index, instances.size())), instance);
    }
}

void remapFoliageKinds(FoliageData& data, std::vector<FoliageKind> kinds)
{
    constexpr int kGone = -1;
    std::vector<int> target(data.kinds.size(), kGone);
    std::vector<bool> taken(data.kinds.size(), false);
    for (std::size_t kind = 0; kind < kinds.size(); ++kind) {
        for (std::size_t from = 0; from < data.kinds.size(); ++from) {
            if (!taken[from] && data.kinds[from] == kinds[kind]) {
                target[from] = static_cast<int>(kind);
                taken[from] = true;
                break;
            }
        }
    }
    const auto claimed = [&](std::size_t kind) {
        return std::ranges::find(target, static_cast<int>(kind)) != target.end();
    };
    for (std::size_t kind = 0; kind < kinds.size(); ++kind) {
        if (kind < data.kinds.size() && !taken[kind] && !claimed(kind)) {
            target[kind] = static_cast<int>(kind);
            taken[kind] = true;
        }
    }
    std::erase_if(data.instances, [&](const FoliageInstance& instance) {
        return instance.kind >= target.size() || target[instance.kind] == kGone;
    });
    for (FoliageInstance& instance : data.instances) {
        instance.kind = static_cast<std::uint32_t>(target[instance.kind]);
    }
    data.kinds = std::move(kinds);
}

FoliageEditing::FoliageEditing(EditorSession& session)
    : m_session(session)
{
}

Foliage* FoliageEditing::target() const
{
    if (m_session.playing()) {
        return nullptr;
    }
    Node* node = m_session.selectedNode();
    auto* foliage = node ? node->getComponent<Foliage>() : nullptr;
    if (!foliage || !foliage->activeAndEnabled() || !dynamic_cast<const Node3D*>(node) || !foliage->current()
        || !isResourceFile(m_session, foliage->data.id)) {
        return nullptr;
    }

    return foliage;
}

std::span<const FoliageKind> FoliageEditing::kinds() const
{
    const Foliage* foliage = target();

    return foliage ? std::span<const FoliageKind>(foliage->current()->kinds) : std::span<const FoliageKind>{};
}

std::optional<SurfaceHit> FoliageEditing::surfaceUnder(const Ray& ray) const
{
    return target() ? raycastSurfaces(m_session.scene(), ray) : std::nullopt;
}

bool FoliageEditing::beginStroke(const SurfaceHit& hit)
{
    endStroke();
    const Foliage* foliage = target();
    if (!foliage) {
        return false;
    }
    const std::span<const FoliageInstance> instances = foliage->instances();
    m_stroke = Stroke{
        .node = foliage->owner()->id(),
        .resource = foliage->data.id,
        .before = std::vector<FoliageInstance>(instances.begin(), instances.end()),
    };
    continueStroke(hit);

    return true;
}

Foliage* FoliageEditing::strokeTarget() const
{
    Node* node = m_stroke ? m_session.findNode(m_stroke->node) : nullptr;
    auto* foliage = node ? node->getComponent<Foliage>() : nullptr;

    return foliage && foliage->data.id == m_stroke->resource ? foliage : nullptr;
}

void FoliageEditing::continueStroke(const SurfaceHit& hit)
{
    Foliage* foliage = strokeTarget();
    if (!foliage) {
        return;
    }
    if (tool == FoliageTool::Erase) {
        foliage->removeInRadius(hit.point, brush.radius, brush.allKinds ? kAnyFoliageKind : brush.kind);

        return;
    }
    paint(*foliage, hit);
}

bool FoliageEditing::allowed(const SurfaceHit& hit) const
{
    const float slope = glm::degrees(std::acos(std::clamp(glm::dot(hit.normal, math::kWorldUp), -1.0f, 1.0f)));
    if (brush.bySlope && (slope < brush.minSlope || slope > brush.maxSlope)) {
        return false;
    }

    return !brush.byHeight || (hit.point.y >= brush.minHeight && hit.point.y <= brush.maxHeight);
}

void FoliageEditing::paint(Foliage& foliage, const SurfaceHit& hit)
{
    const FoliageData* data = foliage.current();
    if (!data || brush.kind >= data->kinds.size()) {
        return;
    }
    const auto& node = static_cast<const Node3D&>(*foliage.owner());
    const Mat4& world = node.worldMatrix();
    const float radius = std::clamp(brush.radius, kMinFoliageBrushRadius, kMaxFoliageBrushRadius);
    const float area = glm::pi<float>() * radius * radius;
    const auto wanted = static_cast<int>(std::lround(brush.density * area / kFoliageDensityArea));

    // Экземпляры вида рядом: сколько их в круге и от кого держать spacing.
    std::vector<Vec3> near;
    int inside = 0;
    for (const FoliageInstance& instance : data->instances) {
        if (instance.kind != brush.kind) {
            continue;
        }
        const Vec3 point(world * Vec4(instance.position, 1.0f));
        const float distance = glm::distance(point, hit.point);
        inside += distance < radius ? 1 : 0;
        if (distance < radius + brush.spacing) {
            near.push_back(point);
        }
    }
    const int attempts = std::min(wanted - inside, kMaxPlantAttempts);
    if (attempts <= 0) {
        return;
    }

    const Vec3 normal = glm::normalize(hit.normal);
    const auto [tangent, bitangent] = foliageBrushAxes(normal);
    const Quat toLocal = glm::inverse(worldRotation(node));
    std::uniform_real_distribution<float> share(0.0f, 1.0f);
    const float squaredSpacing = brush.spacing * brush.spacing;
    for (int attempt = 0; attempt < attempts; ++attempt) {
        // Точка в круге равномерно по площади; луч к поверхности - по нормали
        // под центром кисти с высоты радиуса.
        const float distance = radius * std::sqrt(share(m_random));
        const float angle = glm::two_pi<float>() * share(m_random);
        const Vec3 start = hit.point + (tangent * std::cos(angle) + bitangent * std::sin(angle)) * distance
                           + normal * radius;
        const auto surface = raycastSurfaces(m_session.scene(), Ray{start, -normal});
        if (!surface || glm::distance(surface->point, start) > 2.0f * radius || !allowed(*surface)) {
            continue;
        }
        const bool crowded = std::ranges::any_of(near, [&](const Vec3& other) {
            const Vec3 offset = other - surface->point;

            return glm::dot(offset, offset) < squaredSpacing;
        });
        if (crowded) {
            continue;
        }
        Quat rotation(1.0f, 0.0f, 0.0f, 0.0f);
        if (brush.randomYaw) {
            rotation = glm::angleAxis(glm::two_pi<float>() * share(m_random), math::kWorldUp);
        }
        if (brush.alignToNormal) {
            rotation = glm::rotation(math::kWorldUp, glm::normalize(surface->normal)) * rotation;
        }
        foliage.add({
            .position = node.toLocal(surface->point),
            .rotation = glm::normalize(toLocal * rotation),
            .scale = glm::mix(brush.minScale, brush.maxScale, share(m_random)),
            .kind = brush.kind,
        });
        near.push_back(surface->point);
    }
}

bool FoliageEditing::endStroke()
{
    Foliage* foliage = strokeTarget();
    if (!m_stroke) {
        return false;
    }
    const Stroke stroke = std::move(*m_stroke);
    m_stroke.reset();
    if (!foliage) {
        return false;
    }
    const std::span<const FoliageInstance> instances = foliage->instances();
    FoliageChange change = foliageChange(
        stroke.resource,
        stroke.before,
        std::vector<FoliageInstance>(instances.begin(), instances.end())
    );
    if (change.removed.empty() && change.added.empty()) {
        foliage->resetChanges();

        return false;
    }
    const bool done = m_session.execute(std::make_unique<FoliageStrokeCommand>(std::move(change)));
    m_session.finishEdit();

    return done;
}

bool FoliageEditing::applyChange(const FoliageChange& change, bool forward)
{
    ResourceCache& cache = m_session.resources();
    const FoliageData* current = cache.find<FoliageData>(change.resource);
    const auto& project = m_session.project();
    const auto path = project ? project->resources().path(change.resource) : std::nullopt;
    if (!current || !path) {
        return false;
    }
    FoliageData data = *current;
    applyFoliageChange(data.instances, change, forward);
    if (!writeFoliageFile(project->directory() / *path, data)) {
        log::error("Foliage '{}' is not written", toGenericUtf8(*path));

        return false;
    }
    if (!cache.replace(change.resource, std::move(data))) {
        return false;
    }
    // Копии штриха теперь в ресурсе. В игре копии - правки самой игры.
    if (!m_session.playing()) {
        for (Foliage* foliage : m_session.scene().components<Foliage>()) {
            if (foliage->data.id == change.resource) {
                foliage->resetChanges();
            }
        }
    }

    return true;
}

bool FoliageEditing::changeKinds(ResourceId id, std::vector<FoliageKind> kinds)
{
    ResourceEditing& editing = m_session.resourceEditing();
    const FoliageData* current = editing.find<FoliageData>(id);
    if (!current) {
        return false;
    }
    std::vector<ResourceId> fresh;
    for (const FoliageKind& kind : kinds) {
        const bool known = std::ranges::any_of(current->kinds, [&](const FoliageKind& old) {
            return old.prefab == kind.prefab;
        });
        if (kind.prefab.id != 0 && !known) {
            fresh.push_back(kind.prefab.id);
        }
    }
    const bool done = editing.change<FoliageData>(id, [&](FoliageData& data) {
        remapFoliageKinds(data, std::move(kinds));
    });
    if (!done) {
        return false;
    }
    for (const ResourceId prefab : fresh) {
        enableImpostors(prefab);
    }

    return true;
}

void FoliageEditing::enableImpostors(ResourceId prefab)
{
    const auto& project = m_session.project();
    const FoliageSystem* system = m_session.scene().system<FoliageSystem>();
    if (!project || !system) {
        return;
    }
    std::set<ResourceId> models;
    for (const FoliageParts::Mesh& mesh : system->parts(prefab).meshes) {
        const ResourceId file = project->resources().fileOf(mesh.mesh);
        if (file != 0 && m_session.resources().loadedKind(file) == ModelData::kResourceKind) {
            models.insert(file);
        }
    }
    for (const ResourceId model : models) {
        nlohmann::json import = importSettingsOf(m_session, model);
        if (readImpostorSetting(import)) {
            continue;
        }
        writeImpostorSetting(import, ImpostorSettings{});
        if (applyImportSettings(m_session, model, import)) {
            m_session.impostorBaking().check(model);
        }
    }
}

Node3D* createFoliage(EditorSession& session)
{
    auto& project = session.project();
    const NewResourceType* type = findNewResourceType(FoliageData::kResourceKind);
    if (!project || !type || session.playing()) {
        return nullptr;
    }
    const std::filesystem::path scene = session.scenePath();
    const std::filesystem::path folder = scene.empty() ? std::filesystem::path{} : scene.parent_path();
    ProjectFiles files(*project);
    const std::string name = files.suggestName(*type, folder, Foliage::staticTypeName());
    const auto created = files.createFoliage(folder, name, FoliageData{});
    const ResourceId id = created ? project->resources().id(*created) : 0;
    if (id == 0) {
        return nullptr;
    }
    Scene& current = session.scene();
    current.updateTransforms();
    auto node = std::make_unique<Node3D>();
    node->setName(std::string(Foliage::staticTypeName()));
    node->addComponent<Foliage>().data = {id};
    const auto* parent = dynamic_cast<const Node3D*>(current.root());
    node->transform().setPosition(parent ? parent->toLocal(Vec3(0.0f)) : Vec3(0.0f));

    return dynamic_cast<Node3D*>(session.editing().addBranch(std::move(node), nullptr));
}

} // namespace yqlora::editor
