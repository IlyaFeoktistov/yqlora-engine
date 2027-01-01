#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/scene/NodeId.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace yqlora {

class Cloth;
class ClothBindingCache;
class Rope;
class SoftBody;

// Податливость Jolt (м/Н, обратная жёсткости) по жёсткости от 0 до 1 - по
// степени между мягчайшей и жёстчайшей: на глаз ткань меняется с порядком
// податливости, а не с ней самой. Жёсткость 1 - податливость 0.
YQLORA_API float softCompliance(float stiffness);
// То же, но жёсткость 0 - ограничения нет совсем (так их выключает Jolt).
YQLORA_API float optionalSoftCompliance(float stiffness);

// Дальние связи с ближайшей закреплённой частицей (LRA Jolt) не дают
// висящему телу вытянуться за малое число итераций: частица не дальше
// своего расстояния по телу, умноженного на это число, у совсем мягкого на
// растяжение тела (жёсткость 0) - до вдвое большего.
YQLORA_API float softLraMultiplier(float stretchStiffness);

// Частица, которую ведёт сустав скиннинга: maxDistance 0 - кинематическая.
struct SoftPin {
    std::uint32_t vertex = 0;
    std::uint32_t joint = 0;
    float maxDistance = 0.0f;
};

// Ребро с заданной длиной покоя и податливостью.
struct SoftEdge {
    std::uint32_t a = 0;
    std::uint32_t b = 0;
    float restLength = 0.0f;
    float compliance = 0.0f;
};

// Ресурс, из которого сделано тело: смена его или ревизии перестраивает.
struct SoftSource {
    ResourceId id = 0;
    std::uint64_t revision = 0;

    bool operator==(const SoftSource&) const = default;
};

// Что тип мягкого тела (ткань, верёвка) отдаёт миру: частицы в покое,
// ограничения, закрепление и как частицы рисуются. Мир строит по нему тело
// Jolt и не знает, чьё оно.
struct SoftBodyPlan {
    // Частицы в мире в позе покоя (от неё - длины ограничений и привязка
    // закреплённых) и их массы, кг.
    std::vector<Vec3> rest;
    std::vector<float> masses;
    // Треугольники по частицам: у ткани по ним Jolt строит растяжение,
    // сдвиг и изгиб с этими податливостями.
    std::vector<std::array<std::uint32_t, 3>> faces;
    float stretchCompliance = 0.0f;
    float shearCompliance = 0.0f;
    float bendCompliance = 0.0f;
    // Явные рёбра (верёвка) и её дальние связи: тоже растяжение и изгиб.
    std::vector<SoftEdge> edges;
    float lraMultiplier = 1.0f;
    // Отрезки, на которые дует воздух, как на цилиндр диаметром lineWidth
    // (верёвка); у ткани воздух дует на грани.
    std::vector<std::array<std::uint32_t, 2>> lines;
    float lineWidth = 0.0f;
    // Суставы скиннинга: 0 - узел тела, дальше - узлы якорей.
    std::vector<NodeId> joints;
    std::vector<SoftPin> pins;
    float vertexRadius = 0.0f;
    bool doubleSided = false;
    // Рисуемый меш: копия, которую pose ставит по частицам в осях узла.
    MeshData drawn;
    std::function<void(std::span<const Vec3> local, MeshData& drawn)> pose;
    // Меш из кода хозяина, в который писать (верёвка); пусто - мир заводит
    // свой меш и ставит его рендереру, а уходя отдаёт рендереру его меш.
    ResourceRef ownMesh;
    // Поза покоя рисуемого меша: её хозяин получает обратно, когда тело уходит.
    MeshData restDrawn;
    std::vector<SoftSource> sources;
};

// План тела по его типу; nullopt - тело не из чего строить (нет меша,
// рендерера, узла).
YQLORA_API std::optional<SoftBodyPlan> planSoftBody(const SoftBody& body, ClothBindingCache& bindings);
YQLORA_API std::optional<SoftBodyPlan> planCloth(const Cloth& cloth, ClothBindingCache& bindings);
YQLORA_API std::optional<SoftBodyPlan> planRope(const Rope& rope);

// Ресурсы, из которых тело сделано сейчас: мир сравнивает их с теми, из
// которых оно построено.
YQLORA_API std::vector<SoftSource> softSourcesOf(const SoftBody& body);
YQLORA_API std::vector<SoftSource> clothSources(const Cloth& cloth);

} // namespace yqlora
