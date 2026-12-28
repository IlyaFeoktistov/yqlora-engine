#include "yqlora/animation/InverseKinematics.hpp"

#include "yqlora/physics/CharacterController.hpp"
#include "yqlora/physics/PhysicsQuery.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/Transform3D.hpp"

#include <glm/gtc/constants.hpp>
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
// Стопа сдвинулась вперёд в осях персонажа больше этого за кадр - проносится, м.
constexpr float kFootSwingEpsilon = 0.001f;
// Во сколько раз быстрее сглаживается опускание стопы, чем подъём.
constexpr float kFootDropSpeedup = 3.0f;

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

void IkSystem::restorePosition(Node3D& node)
{
    Transform3D& transform = node.transform();
    const Vec3 current = transform.position();
    const auto found = m_placed.find(node.id());
    if (found != m_placed.end() && glm::length(current - found->second.after) < kTiny) {
        transform.setPosition(found->second.before);

        return;
    }
    m_placed[node.id()] = {.before = current, .after = current};
}

void IkSystem::writePosition(Node3D& node, const Vec3& position)
{
    node.transform().setPosition(position);
    m_placed[node.id()].after = node.transform().position();
}

void IkSystem::reach(
    Node3D& end,
    const Vec3& target,
    const std::optional<Vec3>& pole,
    const std::optional<Quat>& alignTo,
    float weight
)
{
    auto* mid = dynamic_cast<Node3D*>(end.parent());
    auto* root = mid ? dynamic_cast<Node3D*>(mid->parent()) : nullptr;
    if (!root) {
        return;
    }
    const Vec3 a = root->worldPosition();
    const Vec3 b = mid->worldPosition();
    const Vec3 c = end.worldPosition();
    // Без полюса - туда, куда сустав согнут сейчас.
    Vec3 bendTo;
    if (pole) {
        bendTo = *pole;
    } else {
        const Vec3 axis = glm::length(c - a) > kTiny ? glm::normalize(c - a) : Vec3(0.0f, 1.0f, 0.0f);
        bendTo = b + (b - a - axis * glm::dot(b - a, axis));
    }
    const TwoBoneSolution solution = solveTwoBone(a, b, c, target, bendTo);

    // Корень ведёт средний сустав на место, средний - конец.
    const Quat rootWorld = glm::rotation(glm::normalize(b - a), glm::normalize(solution.mid - a))
                           * worldRotation(*root);
    const Quat rootSolved = localFor(*root, rootWorld);
    root->transform().setRotation(rootSolved);
    const Vec3 endNow = end.worldPosition();
    const Quat midWorld = glm::rotation(
                              glm::normalize(endNow - solution.mid),
                              glm::normalize(solution.end - solution.mid)
                          )
                          * worldRotation(*mid);
    const Quat midSolved = glm::normalize(glm::inverse(rootWorld) * midWorld);
    write(*root, rootSolved, weight);
    write(*mid, midSolved, weight);
    if (alignTo) {
        write(end, glm::normalize(glm::inverse(worldRotation(*mid)) * *alignTo), weight);
    }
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
    const auto* poleNode = scene.find<Node3D>(limb.pole);
    reach(
        *end,
        target->worldPosition(),
        poleNode ? std::optional(poleNode->worldPosition()) : std::nullopt,
        limb.alignEnd ? std::optional(worldRotation(*target)) : std::nullopt,
        limb.weight
    );
}

std::vector<Vec3> solveChain(std::vector<Vec3> points, const Vec3& target, float maxBend, int iterations)
{
    if (points.size() < 2) {
        return points;
    }
    std::vector<float> lengths;
    for (std::size_t i = 0; i + 1 < points.size(); ++i) {
        lengths.push_back(glm::length(points[i + 1] - points[i]));
    }
    const Vec3 root = points.front();
    const float limit = glm::radians(std::clamp(maxBend, 0.0f, kNoBendLimit));
    // Звено из from в сторону wanted, не круче limit к звену before.
    const auto bent = [&](const Vec3& before, const Vec3& wanted) {
        if (limit >= glm::pi<float>() || glm::length(before) < kTiny) {
            return wanted;
        }
        const float angle = std::acos(std::clamp(glm::dot(before, wanted), -1.0f, 1.0f));
        if (angle <= limit) {
            return wanted;
        }
        Vec3 axis = glm::cross(before, wanted);
        axis = glm::length(axis) > kTiny ? glm::normalize(axis) : anyPerpendicular(before);

        return glm::normalize(glm::angleAxis(limit, axis) * before);
    };
    const std::size_t last = points.size() - 1;
    for (int pass = 0; pass < std::max(iterations, 1); ++pass) {
        // Назад: конец на цель, звенья к корню, с тем же пределом: без него
        // проход вперёд выпрямляет зигзаг, и согнутая цепочка не сходится.
        points[last] = target;
        Vec3 next(0.0f);
        for (std::size_t i = last; i-- > 0;) {
            const Vec3 link = points[i + 1] - points[i];
            Vec3 direction = glm::length(link) > kTiny ? glm::normalize(link) : Vec3(0.0f, 1.0f, 0.0f);
            direction = bent(next, direction);
            points[i] = points[i + 1] - direction * lengths[i];
            next = direction;
        }
        // Вперёд: корень на место, звенья к концу, с пределом сгиба.
        points[0] = root;
        Vec3 previous(0.0f);
        for (std::size_t i = 0; i < last; ++i) {
            const Vec3 ahead = points[i + 1] - points[i];
            Vec3 direction = glm::length(ahead) > kTiny ? glm::normalize(ahead) : Vec3(0.0f, 1.0f, 0.0f);
            direction = bent(previous, direction);
            points[i + 1] = points[i] + direction * lengths[i];
            previous = direction;
        }
        if (glm::length(points[last] - target) < kTiny * 100.0f) {
            break;
        }
    }

    return points;
}

void IkSystem::solve(ChainIK& chain)
{
    Scene& scene = this->scene();
    const auto* goal = scene.find<Node3D>(chain.target);
    std::vector<Node3D*> bones;
    for (const NodeRef& ref : chain.bones) {
        if (auto* bone = scene.find<Node3D>(ref)) {
            bones.push_back(bone);
        }
    }
    if (!goal || bones.size() < 2) {
        return;
    }
    for (Node3D* bone : bones) {
        restore(*bone);
    }
    std::vector<Vec3> points;
    for (const Node3D* bone : bones) {
        points.push_back(bone->worldPosition());
    }
    const std::vector<Vec3> solved = solveChain(points, goal->worldPosition(), chain.maxBend, chain.iterations);
    // Каждая кость ведёт следующую на её место; родитель уже повёрнут.
    for (std::size_t i = 0; i + 1 < bones.size(); ++i) {
        const Vec3 from = bones[i]->worldPosition();
        const Vec3 now = bones[i + 1]->worldPosition() - from;
        const Vec3 wanted = solved[i + 1] - from;
        if (glm::length(now) < kTiny || glm::length(wanted) < kTiny) {
            continue;
        }
        const Quat world = glm::rotation(glm::normalize(now), glm::normalize(wanted)) * worldRotation(*bones[i]);
        const Quat solvedLocal = localFor(*bones[i], world);
        bones[i]->transform().setRotation(solvedLocal);
        write(*bones[i], solvedLocal, 1.0f);
    }
    // Вес - смесь каждой кости с позой до IK.
    if (chain.weight < 1.0f) {
        for (std::size_t i = 0; i + 1 < bones.size(); ++i) {
            const Quat full = bones[i]->transform().rotation();
            write(*bones[i], full, chain.weight);
        }
    }
}

void IkSystem::solve(FootIK& feet, float deltaSeconds)
{
    Scene& scene = this->scene();
    auto* body = dynamic_cast<Node3D*>(feet.owner());
    auto* left = scene.find<Node3D>(feet.leftFoot);
    auto* right = scene.find<Node3D>(feet.rightFoot);
    auto* hips = scene.find<Node3D>(feet.hips);
    auto* physics = scene.system<PhysicsWorld>();
    if (!body || !left || !right || !hips || !physics) {
        return;
    }
    const auto legOf = [](Node3D& foot) {
        auto* shin = dynamic_cast<Node3D*>(foot.parent());
        auto* thigh = shin ? dynamic_cast<Node3D*>(shin->parent()) : nullptr;

        return std::pair{shin, thigh};
    };
    restorePosition(*hips);
    for (Node3D* foot : {left, right}) {
        const auto [shin, thigh] = legOf(*foot);
        if (!shin || !thigh) {
            return;
        }
        restore(*thigh);
        restore(*shin);
        restore(*foot);
    }
    const Vec3 up(0.0f, 1.0f, 0.0f);
    const float ground = body->worldPosition().y;
    const QueryFilter filter{.mask = static_cast<LayerMask>(feet.layers), .ignore = NodeRef{body->id()}};
    // Подъём земли под стопой от уровня персонажа и её нормаль.
    // В прыжке ноги - как в анимации: земли под ними для IK нет.
    const auto* controller = body->getComponent<CharacterController>();
    FootIK::Feet& state = feet.feet;
    state.airTime = controller && !controller->isGrounded() ? state.airTime + deltaSeconds : 0.0f;
    const bool airborne = state.airTime > kGroundGrace;
    // Земля под точкой: подъём над уровнем персонажа, нормаль и куда попал
    // луч (узел и точка в мире); мимо - уровень персонажа.
    struct Ground {
        float rise = 0.0f;
        Vec3 normal{0.0f, 1.0f, 0.0f};
        NodeId node = 0;
        Vec3 point{0.0f};
    };
    const auto probeAt = [&](const Vec3& position) -> Ground {
        const Ground flat{.rise = 0.0f, .normal = up, .node = 0, .point = Vec3(position.x, ground, position.z)};
        if (airborne) {
            return flat;
        }
        // Луч - от над стопой до maxDrop ниже уровня персонажа, как бы высоко
        // ни поднялась стопа в анимации: задняя нога на толчке поднята, и луч
        // длиной от стопы не доставал бы до нижней ступеньки.
        const Vec3 from(position.x, std::max(position.y, ground) + feet.rayHeight, position.z);
        const auto hit = physics->raycast(from, -up, from.y - (ground - feet.maxDrop), filter);
        if (!hit) {
            return flat;
        }

        return {
            .rise = std::clamp(hit->point.y - ground, -feet.maxDrop, feet.rayHeight),
            .normal = hit->normal,
            .node = hit->node.id,
            .point = hit->point,
        };
    };
    // Запертая точка в мире сейчас: узел, на котором она лежит, мог уехать.
    const auto plantedWorld = [&](NodeId on, const Vec3& at) {
        const auto* node = on != 0 ? dynamic_cast<const Node3D*>(scene.find(on)) : nullptr;

        return node ? node->toWorld(at) : at;
    };
    // Нога, которая в осях персонажа идёт вперёд (к -Z), проносится: она
    // берёт и землю на lookAhead впереди, если та выше. Остальное время нога
    // опорная: встав, она запирается на высоте земли под собой (planted) и
    // держит её, пока снова не пойдёт вперёд, - тело поднимается по
    // ступенькам, а стоящая стопа остаётся на своей.
    struct Probe {
        float rise = 0.0f;
        Vec3 normal{0.0f, 1.0f, 0.0f};
        bool planted = false;
    };
    const auto probe = [&](const Node3D& foot, Vec3& last, bool& planted, NodeId& plantedOn, Vec3& plantedAt) -> Probe {
        const Vec3 position = foot.worldPosition();
        const Vec3 local = body->toLocal(position);
        const bool swinging = state.hasLast && local.z < last.z - kFootSwingEpsilon;
        last = local;
        Ground found = probeAt(position);
        if (airborne || swinging) {
            planted = false;
            if (swinging && feet.lookAhead > 0.0f) {
                const Ground ahead = probeAt(position + body->worldForward() * feet.lookAhead);
                if (ahead.rise > found.rise) {
                    found = ahead;
                }
            }

            return {found.rise, found.normal, false};
        }
        if (!planted) {
            planted = true;
            plantedOn = found.node;
            const auto* node = found.node != 0 ? dynamic_cast<const Node3D*>(scene.find(found.node)) : nullptr;
            const Vec3 point(found.point.x, ground + found.rise, found.point.z);
            plantedAt = node ? node->toLocal(point) : point;
        }

        return {plantedWorld(plantedOn, plantedAt).y - ground, found.normal, true};
    };
    const Probe leftProbe = probe(*left, state.leftLast, state.leftPlanted, state.leftPlantedOn, state.leftPlantedAt);
    const Probe
        rightProbe = probe(*right, state.rightLast, state.rightPlanted, state.rightPlantedOn, state.rightPlantedAt);
    const Vec3 leftNormal = leftProbe.normal;
    const Vec3 rightNormal = rightProbe.normal;
    state.hasLast = true;
    // Сглаживание, не зависящее от частоты кадров.
    const float blend = 1.0f - std::exp(-std::max(feet.smoothing, 0.0f) * deltaSeconds);
    // Вниз стопа идёт быстрее, чем вверх: перенесённая над ступенькой нога
    // не висит над ней, когда уже опирается ниже.
    const float drop = 1.0f - std::exp(-std::max(feet.smoothing, 0.0f) * kFootDropSpeedup * deltaSeconds);
    // Запертая стопа - сразу на своей высоте: сглаживание тянуло бы её за телом.
    const auto follow = [&](float& smoothed, const Probe& found) {
        smoothed = found.planted ? found.rise
                                 : smoothed + (found.rise - smoothed) * (found.rise < smoothed ? drop : blend);
    };
    follow(state.left, leftProbe);
    follow(state.right, rightProbe);
    // Таз опускается, чтобы дотянулась нижняя нога; вверх не поднимается.
    state.hips += (std::min({state.left, state.right, 0.0f}) - state.hips) * blend;
    const float weight = std::clamp(feet.weight, 0.0f, 1.0f);

    const auto* hipsParent = dynamic_cast<const Node3D*>(hips->parent());
    const Vec3 lowered = hips->transform().position()
                         + (hipsParent ? glm::inverse(parentRotation(*hips)) : Quat(1.0f, 0.0f, 0.0f, 0.0f))
                               * (up * state.hips * weight);
    writePosition(*hips, lowered);

    const auto place = [&](Node3D& foot, float rise, const Vec3& normal, Quat& tilt) {
        const Quat animated = worldRotation(foot);
        const Vec3 target = foot.worldPosition() + up * ((rise - state.hips) * weight);
        // Колено - вперёд, куда смотрит персонаж: в покое нога почти прямая,
        // и сгиб "как сейчас" уходил бы вбок - ноги перекрещивались.
        const auto* knee = dynamic_cast<const Node3D*>(foot.parent());
        const std::optional<Vec3> pole = knee ? std::optional<Vec3>(knee->worldPosition() + body->worldForward())
                                              : std::nullopt;
        reach(foot, target, pole, std::nullopt, 1.0f);
        if (!feet.alignToSlope) {
            return;
        }
        const Quat wanted = glm::rotation(up, glm::normalize(normal));
        tilt = glm::slerp(tilt, wanted, blend);
        const Quat slope = glm::slerp(Quat(1.0f, 0.0f, 0.0f, 0.0f), tilt, weight);
        write(foot, localFor(foot, slope * animated), 1.0f);
    };
    place(*left, state.left, leftNormal, state.leftTilt);
    place(*right, state.right, rightNormal, state.rightTilt);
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

void IkSystem::update(float deltaSeconds)
{
    Scene& scene = this->scene();
    for (TwoBoneIK* limb : scene.components<TwoBoneIK>()) {
        if (limb->activeAndEnabled()) {
            solve(*limb);
        }
    }
    for (ChainIK* chain : scene.components<ChainIK>()) {
        if (chain->activeAndEnabled()) {
            solve(*chain);
        }
    }
    for (FootIK* feet : scene.components<FootIK>()) {
        if (feet->activeAndEnabled()) {
            solve(*feet, deltaSeconds);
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
