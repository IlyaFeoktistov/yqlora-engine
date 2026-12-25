#include "yqlora/animation/Ragdoll.hpp"

#include "yqlora/physics/PhysicsWorldAccess.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/render/MeshSkin.hpp"
#include "yqlora/render/SkinData.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <limits>
#include <ranges>

namespace yqlora {

namespace {

// Капсула, а не коробка: самая длинная сторона длиннее остальных во столько раз.
constexpr float kCapsuleElongation = 1.3f;
// Меньше вершин у кости - формы ей не построить.
constexpr std::size_t kMinPartVertices = 4;
// Поворот формы, при котором её ось Y идёт вдоль оси кости X, Y или Z, градусы.
const Vec3 kAlongAxis[] = {{0.0f, 0.0f, -90.0f}, {0.0f, 0.0f, 0.0f}, {90.0f, 0.0f, 0.0f}};

struct Extent {
    Vec3 min{std::numeric_limits<float>::max()};
    Vec3 max{std::numeric_limits<float>::lowest()};
    std::size_t count = 0;
};

// Первый узел ветки с мешем со скином.
const Node* skinnedNode(const Node& root)
{
    if (root.getComponent<MeshSkin>() && root.getComponent<MeshRenderer>()) {
        return &root;
    }
    for (const auto& child : root.children()) {
        if (const Node* found = skinnedNode(*child)) {
            return found;
        }
    }

    return nullptr;
}

// Самая сильная кость вершины.
int dominantJoint(const VertexSkin& skin)
{
    int best = 0;
    for (int i = 1; i < 4; ++i) {
        if (skin.weights[i] > skin.weights[best]) {
            best = i;
        }
    }

    return static_cast<int>(skin.joints[best]);
}

RagdollPart fitPart(const NodeRef& bone, const Extent& extent)
{
    const Vec3 size = extent.max - extent.min;
    RagdollPart part{.bone = bone, .center = (extent.min + extent.max) * 0.5f};
    int longest = 0;
    for (int axis = 1; axis < 3; ++axis) {
        if (size[axis] > size[longest]) {
            longest = axis;
        }
    }
    const float across = std::max(size[(longest + 1) % 3], size[(longest + 2) % 3]);
    if (size[longest] > across * kCapsuleElongation) {
        // Капсула касается сторон поперёк своей оси: её диаметр - их среднее.
        const float diameter = (size[(longest + 1) % 3] + size[(longest + 2) % 3]) * 0.5f;
        part.shape = RagdollShape::Capsule;
        part.rotation = kAlongAxis[longest];
        part.size = {diameter, size[longest], diameter};
    } else {
        part.shape = RagdollShape::Box;
        part.size = size;
    }

    return part;
}

} // namespace

void Ragdoll::setParts(std::vector<RagdollPart> parts)
{
    m_parts = std::move(parts);
    changed();
}

void Ragdoll::setMode(RagdollMode mode)
{
    m_mode = mode;
    tuned();
}

void Ragdoll::setStiffness(float stiffness)
{
    m_stiffness = std::max(stiffness, 0.0f);
    tuned();
}

void Ragdoll::setDamping(float damping)
{
    m_damping = std::max(damping, 0.0f);
    tuned();
}

void Ragdoll::setMaxTorque(float torque)
{
    m_maxTorque = std::max(torque, 0.0f);
    tuned();
}

void Ragdoll::setMaterial(Ref<PhysicsMaterialData> material)
{
    m_material = material;
    changed();
}

int Ragdoll::partOf(const NodeRef& bone) const
{
    const auto found = std::ranges::find(m_parts, bone, &RagdollPart::bone);

    return found != m_parts.end() ? static_cast<int>(found - m_parts.begin()) : -1;
}

void Ragdoll::changed()
{
    PhysicsWorldAccess::changed(*this);
}

void Ragdoll::tuned()
{
    PhysicsWorldAccess::tuned(*this);
}

void Ragdoll::onEnterScene()
{
    PhysicsWorldAccess::changed(*this);
}

void Ragdoll::onExitScene()
{
    PhysicsWorldAccess::left(*this);
}

std::vector<RagdollPart> ragdollParts(const Node3D& root, ResourceCache& resources, float mass)
{
    const Node* node = skinnedNode(root);
    if (!node) {
        return {};
    }
    const auto& meshSkin = *node->getComponent<MeshSkin>();
    const MeshData* mesh = resources.find<MeshData>(node->getComponent<MeshRenderer>()->mesh().id);
    const SkinData* skin = resources.find<SkinData>(meshSkin.skin.id);
    if (!mesh || !skin || mesh->skin.size() != mesh->vertices.size()) {
        return {};
    }
    const std::size_t bones = std::min(skin->inverseBindMatrices.size(), meshSkin.bones.size());
    // Вершины в осях своей самой сильной кости, в позе привязки.
    std::vector<Extent> extents(bones);
    for (std::size_t i = 0; i < mesh->vertices.size(); ++i) {
        const int joint = dominantJoint(mesh->skin[i]);
        if (joint < 0 || static_cast<std::size_t>(joint) >= bones) {
            continue;
        }
        const auto index = static_cast<std::size_t>(joint);
        const Vec3 local = Vec3(skin->inverseBindMatrices[index] * Vec4(mesh->vertices[i].position, 1.0f));
        Extent& extent = extents[index];
        extent.min = glm::min(extent.min, local);
        extent.max = glm::max(extent.max, local);
        ++extent.count;
    }
    std::vector<RagdollPart> parts;
    float volume = 0.0f;
    for (std::size_t i = 0; i < bones; ++i) {
        if (extents[i].count < kMinPartVertices || meshSkin.bones[i].id == 0) {
            continue;
        }
        parts.push_back(fitPart(meshSkin.bones[i], extents[i]));
        const Vec3 size = extents[i].max - extents[i].min;
        parts.back().mass = size.x * size.y * size.z;
        volume += parts.back().mass;
    }
    for (RagdollPart& part : parts) {
        part.mass = volume > 0.0f ? std::max(mass * part.mass / volume, kMinRagdollSize) : kMinRagdollSize;
    }

    return parts;
}

} // namespace yqlora
