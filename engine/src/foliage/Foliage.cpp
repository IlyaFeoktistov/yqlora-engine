#include "yqlora/foliage/Foliage.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/physics/PhysicsWorldAccess.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

const FoliageData* Foliage::current() const
{
    if (m_changed) {
        return &*m_changed;
    }
    const Scene* scene = owner() ? owner()->scene() : nullptr;

    return scene && data.id != 0 ? scene->services().resources().get<FoliageData>(data.id).data : nullptr;
}

std::span<const FoliageInstance> Foliage::instances() const
{
    const FoliageData* foliage = current();

    return foliage ? std::span<const FoliageInstance>(foliage->instances) : std::span<const FoliageInstance>{};
}

FoliageData& Foliage::editable()
{
    if (!m_changed) {
        const FoliageData* source = current();
        m_changed = source ? *source : FoliageData{};
    }
    ++m_changes;

    return *m_changed;
}

std::optional<std::size_t> Foliage::add(const FoliageInstance& instance)
{
    const FoliageData* foliage = current();
    if (!foliage || instance.kind >= foliage->kinds.size()) {
        return std::nullopt;
    }
    FoliageData& changed = editable();
    changed.instances.push_back(instance);

    return changed.instances.size() - 1;
}

bool Foliage::remove(std::size_t index)
{
    if (index >= instances().size()) {
        return false;
    }
    FoliageData& changed = editable();
    changed.instances.erase(changed.instances.begin() + static_cast<std::ptrdiff_t>(index));

    return true;
}

std::size_t Foliage::removeInRadius(const Vec3& point, float radius, std::uint32_t kind)
{
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!node || instances().empty()) {
        return 0;
    }
    const Mat4& world = node->worldMatrix();
    const float squared = radius * radius;
    const auto inside = [&](const FoliageInstance& instance) {
        if (kind != kAnyFoliageKind && instance.kind != kind) {
            return false;
        }
        const Vec3 offset = Vec3(world * Vec4(instance.position, 1.0f)) - point;

        return glm::dot(offset, offset) < squared;
    };
    if (std::ranges::none_of(instances(), inside)) {
        return 0;
    }

    return std::erase_if(editable().instances, inside);
}

std::optional<std::size_t> Foliage::instanceAt(const RaycastHit& hit) const
{
    if (!owner() || hit.node.id != owner()->id() || hit.instance == kNoInstance
        || static_cast<std::size_t>(hit.instance) >= instances().size()) {
        return std::nullopt;
    }

    return static_cast<std::size_t>(hit.instance);
}

void Foliage::onEnterScene()
{
    if (PhysicsWorld* world = owner()->scene()->system<PhysicsWorld>()) {
        PhysicsWorldAccess::ensureWorld(*world);
    }
}

std::uint64_t Foliage::revision() const
{
    // Ревизия ресурса - сменился файл; правки копии - поверх.
    const Scene* scene = owner() ? owner()->scene() : nullptr;
    const std::uint64_t source = scene && data.id != 0
                                     ? scene->services().resources().get<FoliageData>(data.id).revision
                                     : 0;

    constexpr std::uint64_t kSourceStep = 1ULL << 32;

    return source * kSourceStep + m_changes;
}

void Foliage::resetChanges()
{
    m_changed.reset();
    ++m_changes;
}

} // namespace yqlora
