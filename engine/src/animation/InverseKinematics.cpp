#include "yqlora/animation/InverseKinematics.hpp"

#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/Transform3D.hpp"

#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

// Короче этого вектор - без направления.
constexpr float kTiny = 1.0e-6f;
// Повороты ближе этого (по скалярному произведению) - один и тот же.
constexpr float kSameRotation = 1.0f - 1.0e-6f;
// Проходов наведения: второй добирает то, что сдвинул первый, когда
// указатель не в оси вращения (ствол в руке).
constexpr int kAimPasses = 2;

Quat worldRotation(const Node3D& node)
{
    Mat3 basis(node.worldMatrix());
    for (int i = 0; i < 3; ++i) {
        basis[i] = glm::normalize(basis[i]);
    }

    return glm::normalize(glm::quat_cast(basis));
}

Quat parentRotation(const Node3D& node)
{
    const auto* parent = dynamic_cast<const Node3D*>(node.parent());

    return parent ? worldRotation(*parent) : Quat(1.0f, 0.0f, 0.0f, 0.0f);
}

// Местный поворот, при котором мировой у node - world.
Quat localFor(const Node3D& node, const Quat& world)
{
    return glm::normalize(glm::inverse(parentRotation(node)) * world);
}

// Любое направление, перпендикулярное direction (единичному).
Vec3 anyPerpendicular(const Vec3& direction)
{
    const Vec3 other = std::abs(direction.y) < 0.9f ? Vec3(0.0f, 1.0f, 0.0f) : Vec3(1.0f, 0.0f, 0.0f);

    return glm::normalize(glm::cross(direction, other));
}

} // namespace

TwoBoneSolution solveTwoBone(const Vec3& root, const Vec3& mid, const Vec3& end, const Vec3& target, const Vec3& pole)
{
    const float upper = glm::length(mid - root);
    const float lower = glm::length(end - mid);
    Vec3 toTarget = target - root;
    float distance = glm::length(toTarget);
    const Vec3 direction = distance > kTiny ? toTarget / distance : glm::normalize(end - root);
    distance = std::clamp(distance, std::abs(upper - lower), upper + lower);
    // Сгиб - к полюсу, перпендикулярно направлению на цель.
    Vec3 bend = (pole - root) - direction * glm::dot(pole - root, direction);
    bend = glm::length(bend) > kTiny ? glm::normalize(bend) : anyPerpendicular(direction);
    // Угол у корня по теореме косинусов.
    const float cosine = distance > kTiny && upper > kTiny
                             ? std::clamp(
                                   (upper * upper + distance * distance - lower * lower) / (2.0f * upper * distance),
                                   -1.0f,
                                   1.0f
                               )
                             : 1.0f;
    const float sine = std::sqrt(std::max(0.0f, 1.0f - cosine * cosine));

    return {
        .mid = root + direction * (upper * cosine) + bend * (upper * sine),
        .end = root + direction * distance,
    };
}

void IkSystem::restore(Node3D& bone)
{
    Transform3D& transform = bone.transform();
    const Quat current = transform.rotation();
    const auto found = m_written.find(bone.id());
    if (found != m_written.end() && std::abs(glm::dot(current, found->second.after)) >= kSameRotation) {
        transform.setRotation(found->second.before);

        return;
    }
    m_written[bone.id()] = {.before = current, .after = current};
}

void IkSystem::write(Node3D& bone, const Quat& solved, float weight)
{
    Written& entry = m_written[bone.id()];
    bone.transform().setRotation(glm::slerp(entry.before, solved, std::clamp(weight, 0.0f, 1.0f)));
    entry.after = bone.transform().rotation();
}

void IkSystem::solve(TwoBoneIK& limb)
{
    Scene& scene = this->scene();
    auto* end = scene.find<Node3D>(limb.end);
    auto* mid = end ? dynamic_cast<Node3D*>(end->parent()) : nullptr;
    auto* root = mid ? dynamic_cast<Node3D*>(mid->parent()) : nullptr;
    const auto* target = scene.find<Node3D>(limb.target);
    if (!root || !target) {
        return;
    }
    restore(*root);
    restore(*mid);
    restore(*end);
    const Vec3 a = root->worldPosition();
    const Vec3 b = mid->worldPosition();
    const Vec3 c = end->worldPosition();
    // Без полюса - туда, куда сустав согнут сейчас.
    Vec3 pole;
    if (const auto* poleNode = scene.find<Node3D>(limb.pole)) {
        pole = poleNode->worldPosition();
    } else {
        const Vec3 axis = glm::length(c - a) > kTiny ? glm::normalize(c - a) : Vec3(0.0f, 1.0f, 0.0f);
        pole = b + (b - a - axis * glm::dot(b - a, axis));
    }
    const TwoBoneSolution solution = solveTwoBone(a, b, c, target->worldPosition(), pole);

    // Корень ведёт средний сустав на место, средний - конец.
    const Quat rootWorld = glm::rotation(glm::normalize(b - a), glm::normalize(solution.mid - a))
                           * worldRotation(*root);
    const Quat rootSolved = localFor(*root, rootWorld);
    root->transform().setRotation(rootSolved);
    const Vec3 endNow = end->worldPosition();
    const Quat midWorld = glm::rotation(
                              glm::normalize(endNow - solution.mid),
                              glm::normalize(solution.end - solution.mid)
                          )
                          * worldRotation(*mid);
    const Quat midSolved = glm::normalize(glm::inverse(rootWorld) * midWorld);
    write(*root, rootSolved, limb.weight);
    write(*mid, midSolved, limb.weight);
    if (limb.alignEnd) {
        write(*end, glm::normalize(glm::inverse(worldRotation(*mid)) * worldRotation(*target)), limb.weight);
    }
}

void IkSystem::solve(
    const std::vector<NodeRef>& bones,
    Node3D& pointer,
    const Vec3& forward,
    const NodeRef& target,
    float maxAngle,
    float weight
)
{
    Scene& scene = this->scene();
    const auto* goal = scene.find<Node3D>(target);
    std::vector<Node3D*> chain;
    for (const NodeRef& ref : bones) {
        if (auto* bone = scene.find<Node3D>(ref)) {
            chain.push_back(bone);
        }
    }
    if (!goal || chain.empty() || glm::length(forward) < kTiny) {
        return;
    }
    for (Node3D* bone : chain) {
        restore(*bone);
    }
    // Предел - от позы анимации: столько можно повернуть за все проходы.
    float budget = glm::radians(std::max(maxAngle, 0.0f));
    for (int pass = 0; pass < kAimPasses && budget > 0.0f; ++pass) {
        const Vec3 looking = glm::normalize(worldRotation(pointer) * glm::normalize(forward));
        const Vec3 wanted = goal->worldPosition() - pointer.worldPosition();
        if (glm::length(wanted) < kTiny) {
            return;
        }
        const Quat turn = glm::rotation(looking, glm::normalize(wanted));
        const float angle = std::min(glm::angle(turn), budget);
        if (angle < kTiny) {
            return;
        }
        budget -= angle;
        const Vec3 axis = glm::axis(turn);
        // Поровну на каждую кость: родитель увозит детей, повороты складываются.
        const float share = angle * std::clamp(weight, 0.0f, 1.0f) / static_cast<float>(chain.size());
        for (Node3D* bone : chain) {
            const Quat world = glm::angleAxis(share, axis) * worldRotation(*bone);
            write(*bone, localFor(*bone, world), 1.0f);
        }
    }
}

void IkSystem::update(float /*deltaSeconds*/)
{
    Scene& scene = this->scene();
    for (TwoBoneIK* limb : scene.components<TwoBoneIK>()) {
        if (limb->activeAndEnabled()) {
            solve(*limb);
        }
    }
    for (LookAtIK* look : scene.components<LookAtIK>()) {
        Node3D* head = look->activeAndEnabled() && !look->bones.empty() ? scene.find<Node3D>(look->bones.back())
                                                                        : nullptr;
        if (head) {
            solve(look->bones, *head, look->forward, look->target, look->maxAngle, look->weight);
        }
    }
    for (AimIK* aim : scene.components<AimIK>()) {
        Node3D* pointer = aim->activeAndEnabled() ? scene.find<Node3D>(aim->pointer) : nullptr;
        if (pointer) {
            solve(aim->bones, *pointer, Vec3(0.0f, 0.0f, -1.0f), aim->target, aim->maxAngle, aim->weight);
        }
    }
}

} // namespace yqlora
