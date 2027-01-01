#include "yqlora/editor/ClothEditing.hpp"

#include "yqlora/editor/ComponentSnapshot.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/physics/Cloth.hpp"
#include "yqlora/physics/ClothMesh.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/physics/PhysicsWorldAccess.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace yqlora::editor {

namespace {

// Значения заготовки: ткань и её воздух.
struct PresetValues {
    float stretch;
    float shear;
    float bend;
    float massPerArea;
    float damping;
    float drag;
    float lift;
    float wind;
    int iterations;
    float thickness;
};

// Флаг лёгкий и живо полощется; штора тяжелее и вялая; плащ плотный;
// парус держит форму и ловит ветер; сетка - без сдвига и изгиба, ветер
// проходит сквозь ячейки.
constexpr std::array<PresetValues, 5> kPresets{{
    {1.0f, 0.9f, 0.1f, 0.15f, 0.05f, 1.0f, 0.6f, 1.0f, 8, 0.01f},
    {1.0f, 0.9f, 0.3f, 0.4f, 0.3f, 1.0f, 0.3f, 0.5f, 8, 0.01f},
    {1.0f, 0.9f, 0.4f, 0.5f, 0.2f, 1.2f, 0.4f, 1.0f, 10, 0.02f},
    {1.0f, 1.0f, 0.2f, 0.6f, 0.05f, 1.3f, 1.0f, 1.0f, 12, 0.01f},
    {0.9f, 0.0f, 0.0f, 0.1f, 0.1f, 0.2f, 0.0f, 0.3f, 6, 0.01f},
}};

// Попадание луча в треугольник (Мёллер - Трумбор): расстояние по лучу.
std::optional<float> rayTriangle(const Ray& ray, const Vec3& a, const Vec3& b, const Vec3& c)
{
    const Vec3 edge1 = b - a;
    const Vec3 edge2 = c - a;
    const Vec3 across = glm::cross(ray.direction, edge2);
    const float determinant = glm::dot(edge1, across);
    if (std::abs(determinant) <= math::kEpsilon) {
        return std::nullopt;
    }
    const float inverse = 1.0f / determinant;
    const Vec3 toOrigin = ray.origin - a;
    const float u = glm::dot(toOrigin, across) * inverse;
    if (u < 0.0f || u > 1.0f) {
        return std::nullopt;
    }
    const Vec3 up = glm::cross(toOrigin, edge1);
    const float v = glm::dot(ray.direction, up) * inverse;
    if (v < 0.0f || u + v > 1.0f) {
        return std::nullopt;
    }
    const float t = glm::dot(edge2, up) * inverse;

    return t >= 0.0f ? std::optional(t) : std::nullopt;
}

} // namespace

void applyClothPreset(Cloth& cloth, ClothPreset preset)
{
    const PresetValues& values = kPresets[static_cast<std::size_t>(preset)];
    cloth.setStretchStiffness(values.stretch);
    cloth.setShearStiffness(values.shear);
    cloth.setBendStiffness(values.bend);
    cloth.setMassPerArea(values.massPerArea);
    cloth.setDamping(values.damping);
    cloth.setDragCoefficient(values.drag);
    cloth.setLiftCoefficient(values.lift);
    cloth.setWindInfluence(values.wind);
    cloth.setIterations(values.iterations);
    cloth.setThickness(values.thickness);
}

float clothBrushFalloff(float distance, float size)
{
    if (size <= 0.0f || distance >= size) {
        return 0.0f;
    }

    return 1.0f - glm::smoothstep(0.0f, 1.0f, distance / size);
}

std::vector<float> paintPinWeights(
    std::span<const float> weights,
    std::span<const Vec3> particles,
    const Vec3& point,
    const ClothPinBrush& brush
)
{
    std::vector<float> painted(weights.begin(), weights.end());
    painted.resize(std::max(painted.size(), particles.size()), kFreeWeight);
    for (std::size_t i = 0; i < particles.size(); ++i) {
        const float falloff = clothBrushFalloff(glm::length(particles[i] - point), brush.size);
        if (falloff > 0.0f) {
            painted[i] = glm::mix(painted[i], std::clamp(brush.value, kPinnedWeight, kFreeWeight), falloff);
        }
    }
    // Свободные в конце списка не нужны: за его концом и так свобода.
    while (!painted.empty() && painted.back() >= kFreeWeight) {
        painted.pop_back();
    }

    return painted;
}

ClothParticles clothParticles(const Cloth& cloth, ResourceCache& resources)
{
    const auto* node = dynamic_cast<const Node3D*>(cloth.owner());
    const auto* renderer = node ? node->getComponent<MeshRenderer>() : nullptr;
    if (!renderer) {
        return {};
    }
    const ResourceId source = cloth.simMesh().id != 0 ? cloth.simMesh().id : renderer->mesh().id;
    const LoadedData<MeshData> mesh = resources.get<MeshData>(source);
    if (!mesh) {
        return {};
    }
    const ClothMesh welded = weldClothMesh(*mesh.data);
    ClothParticles particles;
    particles.triangles = welded.triangles;
    particles.positions.reserve(welded.positions.size());
    for (const Vec3& point : welded.positions) {
        particles.positions.push_back(Vec3(node->worldMatrix() * Vec4(point, 1.0f)));
    }

    return particles;
}

std::optional<Vec3> clothHit(const ClothParticles& particles, const Ray& ray)
{
    std::optional<float> nearest;
    for (const auto& triangle : particles.triangles) {
        const std::optional<float> t = rayTriangle(
            ray,
            particles.positions[triangle[0]],
            particles.positions[triangle[1]],
            particles.positions[triangle[2]]
        );
        if (t && (!nearest || *t < *nearest)) {
            nearest = t;
        }
    }

    return nearest ? std::optional(ray.at(*nearest)) : std::nullopt;
}

ClothEditing::ClothEditing(EditorSession& session)
    : m_session(session)
{
}

ClothEditing::~ClothEditing() = default;

Cloth* ClothEditing::target() const
{
    Node* node = m_session.selectedNode();

    return node && !m_session.playing() ? node->getComponent<Cloth>() : nullptr;
}

const ClothParticles& ClothEditing::particles()
{
    const Cloth* cloth = target();
    m_particles = cloth ? clothParticles(*cloth, m_session.resources()) : ClothParticles{};

    return m_particles;
}

bool ClothEditing::beginStroke(const Ray& ray)
{
    Cloth* cloth = target();
    if (!cloth || !clothHit(particles(), ray)) {
        return false;
    }
    m_stroke = std::make_unique<ComponentSnapshot>(m_session.scene().services().registry(), *cloth);
    paintAt(ray);

    return true;
}

void ClothEditing::continueStroke(const Ray& ray)
{
    if (m_stroke) {
        paintAt(ray);
    }
}

void ClothEditing::paintAt(const Ray& ray)
{
    Cloth* cloth = target();
    const ClothParticles& current = particles();
    const std::optional<Vec3> hit = clothHit(current, ray);
    if (!cloth || !hit) {
        return;
    }
    cloth->setPinWeights(paintPinWeights(cloth->pinWeights(), current.positions, *hit, brush));
}

bool ClothEditing::endStroke()
{
    std::unique_ptr<ComponentSnapshot> before = std::move(m_stroke);
    Cloth* cloth = target();

    return before && cloth && m_session.editing().commitComponentEdit(*cloth, *before);
}

bool ClothEditing::applyPreset(ClothPreset preset)
{
    Cloth* cloth = target();
    if (!cloth) {
        return false;
    }
    const ComponentSnapshot before(m_session.scene().services().registry(), *cloth);
    applyClothPreset(*cloth, preset);

    return m_session.editing().commitComponentEdit(*cloth, before);
}

std::vector<SoftBody*> ClothEditing::previewBodies() const
{
    std::vector<SoftBody*> bodies;
    Node* node = m_session.selectedNode();
    if (!node) {
        return bodies;
    }
    for (const auto& component : node->components()) {
        if (auto* body = dynamic_cast<SoftBody*>(component.get())) {
            bodies.push_back(body);
        }
    }

    return bodies;
}

void ClothEditing::setPreviewing(bool previewing)
{
    if (!previewing) {
        stopPreview();

        return;
    }
    if (m_session.playing()) {
        return;
    }
    m_previewing = true;
    m_previewNode = m_session.selectedNode();
    for (SoftBody* body : previewBodies()) {
        PhysicsWorldAccess::previewSoftBody(*body, true);
    }
}

void ClothEditing::stopPreview()
{
    if (!m_previewing) {
        return;
    }
    m_previewing = false;
    m_previewNode = nullptr;
    for (SoftBody* body : previewBodies()) {
        PhysicsWorldAccess::previewSoftBody(*body, false);
    }
}

void ClothEditing::resetPreview()
{
    if (!m_previewing) {
        return;
    }
    stopPreview();
    setPreviewing(true);
}

void ClothEditing::update(float deltaSeconds)
{
    if (!m_previewing) {
        return;
    }
    // Выбор сменился или началась игра: просмотр прежнего узла кончился.
    if (m_session.playing() || m_session.selectedNode() != m_previewNode) {
        // Узел мог уйти из сцены: тела прежнего узла ищутся заново по сцене.
        m_previewing = false;
        for (Node* node = const_cast<Node*>(m_previewNode); node != nullptr; node = nullptr) {
            if (m_session.scene().find(node->id()) != node) {
                break;
            }
            for (const auto& component : node->components()) {
                if (auto* body = dynamic_cast<SoftBody*>(component.get())) {
                    PhysicsWorldAccess::previewSoftBody(*body, false);
                }
            }
        }
        m_previewNode = nullptr;

        return;
    }
    if (auto* world = m_session.scene().system<PhysicsWorld>()) {
        PhysicsWorldAccess::stepSoftBodyPreviews(*world, deltaSeconds);
    }
}

} // namespace yqlora::editor
