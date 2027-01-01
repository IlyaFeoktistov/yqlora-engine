#pragma once

// Только для кода движка, который включает Jolt (Jolt.h - раньше этого файла).

#include "yqlora/math/Math.hpp"
#include "yqlora/physics/ClothLevels.hpp"
#include "yqlora/physics/SoftBodyPlan.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/scene/Layers.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/ObjectId.hpp"

#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/SoftBody/SoftBodyContactListener.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <span>
#include <unordered_map>
#include <vector>

namespace JPH {

class PhysicsSystem;
class TempAllocator;

} // namespace JPH

namespace yqlora {

class ClothBindingCache;
class DebugLines;
class PhysicsBodies;
class PhysicsMaterialCache;
class Scene;
class SoftBody;
class WindSystem;

// Мягкие тела мира сцены (SoftBody: ткани и верёвки): у каждого своё мягкое
// тело Jolt по плану его типа (SoftBodyPlan). Закреплённые частицы ведёт
// скиннинг мягкого тела Jolt: суставы - узел тела и узлы якорей, частица с
// наибольшим расстоянием 0 кинематическая, иначе она не дальше него от
// своего места у якоря. После шага частицы ставят рисуемый меш (меш из
// кода на MeshRenderer узла). Перед шагом на грани и отрезки действует
// воздух (ветер и сопротивление), а бюджет скорости решает, с какими
// итерациями идёт тело и не замерло ли оно. Мягкие тела есть только в
// идущей сцене. Заодно фильтр касаний мягких тел: слои тела и персонажи.
class PhysicsSoftBodies final : public JPH::SoftBodyContactListener {
public:
    PhysicsSoftBodies(
        Scene& scene,
        JPH::PhysicsSystem& system,
        PhysicsBodies& bodies,
        PhysicsMaterialCache& materials,
        ClothBindingCache& bindings,
        JPH::TempAllocator& allocator
    );
    ~PhysicsSoftBodies() override;

    PhysicsSoftBodies(const PhysicsSoftBodies&) = delete;
    PhysicsSoftBodies& operator=(const PhysicsSoftBodies&) = delete;

    // Тело вошло в сцену или его нужно построить заново.
    void changed(SoftBody& body);
    // Значения, которые применяются к готовому телу.
    void tuned(SoftBody& body);
    void left(const SoftBody& body);

    // Строит, перестраивает и убирает тела (участие в игре, ресурсы, слой),
    // затем раздаёт уровни бюджета скорости.
    void sync();
    // Перед шагом: закреплённые частицы - к якорям, воздух, фильтры касаний.
    void beforeStep(float stepSeconds);
    // После шага: положения частиц.
    void afterStep();
    // Рисуемые меши - положение между двумя последними шагами (fraction - доля шага).
    void interpolate(float fraction);

    // Просмотр в редактируемой сцене: тело строится и идёт своим шагом
    // Jolt (stepPreviews), хотя сцена не играет; выключенный просмотр
    // убирает тело, и рисуемый меш возвращается в позу покоя.
    void preview(const SoftBody& body, bool on);
    bool previewed(const SoftBody& body) const;
    // Шаги просмотра за кадр редактора deltaSeconds, шагом stepSeconds.
    void stepPreviews(float deltaSeconds, float stepSeconds);

    void teleport(const SoftBody& body);
    void addImpulse(const SoftBody& body, const Vec3& position, const Vec3& impulse, float radius);
    bool frozen(const SoftBody& body) const;
    int activeIterations(const SoftBody& body) const;
    int vertexCount(const SoftBody& body) const;
    Vec3 vertexPosition(const SoftBody& body, int vertex) const;

    std::size_t softBodyCount() const;

    // Канал physics.cloth: частицы (закреплённые своим цветом) и ускорение,
    // которое им дал воздух на последнем шаге.
    void drawDebug(DebugLines& lines) const;

    JPH::SoftBodyValidateResult OnSoftBodyContactValidate(
        const JPH::Body& softBody,
        const JPH::Body& otherBody,
        JPH::SoftBodyContactSettings& settings
    ) override;

private:
    // С чем тело сталкивается: копия свойств для потоков шага.
    struct Filter {
        LayerMask mask = kAllLayers;
        bool characters = true;
    };

    struct Entry {
        SoftBody* body = nullptr;
        JPH::BodyID id;
        // Ресурсы, из которых построено тело, и слой его узла.
        std::vector<SoftSource> sources;
        int layer = 0;
        std::size_t particleCount = 0;
        // Закреплена ли частица и ускорение от воздуха на последнем шаге, м/с^2.
        std::vector<bool> pinned;
        std::vector<Vec3> air;
        // Отрезки, на которые дует воздух, и их ширина.
        std::vector<std::array<std::uint32_t, 2>> lines;
        float lineWidth = 0.0f;
        // Узлы суставов скиннинга: 0 - узел тела, дальше - якоря.
        std::vector<NodeId> joints;
        // Мировые матрицы суставов на последнем шаге: сдвиг будит тело.
        std::vector<Mat4> jointWorlds;
        // Частицы в мире после двух последних шагов.
        std::vector<Vec3> previous;
        std::vector<Vec3> current;
        // Мировая матрица узла на последнем шаге: от неё считает teleport.
        Mat4 stepNode{1.0f};
        // Рисуемый меш: его вершины и как их ставят частицы.
        MeshData drawn;
        std::function<void(std::span<const Vec3>, MeshData&)> pose;
        // Меш из кода, в который пишется рисуемый меш; свой (ownsMesh) мир
        // убирает и отдаёт рендереру его меш, чужой (верёвки) получает обратно
        // позу покоя restDrawn.
        ResourceRef runtimeMesh;
        bool ownsMesh = true;
        MeshData restDrawn;
        // Матрица узла, с которой меш записан последним; нужно ли писать снова.
        Mat4 drawnNode{1.0f};
        bool stale = true;
        bool dirty = true;
        bool tune = false;
        // Уровень по дальности и применённое состояние: замерло ли, с
        // какими итерациями; матрица узла, когда замерло.
        ClothLevel level = ClothLevel::Full;
        bool frozen = false;
        int iterations = 0;
        Mat4 frozenNode{1.0f};
        // Шар вокруг частиц после последнего шага: для дальности и экрана.
        Vec3 center{0.0f};
        float radius = 0.0f;
        bool warnedSize = false;
    };

    void build(Entry& entry);
    void destroy(Entry& entry);
    void configure(Entry& entry);
    void releaseMesh(Entry& entry);
    // Уровни бюджета скорости по главной камере и бюджету проекта.
    void plan();
    void freeze(Entry& entry);
    void thaw(Entry& entry);
    // Переносит все частицы преобразованием мира shift (узел тела сдвинут).
    void carry(Entry& entry, const Mat4& shift);
    // Сопротивление и подъём граней и отрезков от ветра за шаг stepSeconds.
    void blow(Entry& entry, float stepSeconds, float airDensity, const WindSystem* wind);
    void bound(Entry& entry);
    // Шаг одного тела: перед ним (якоря, воздух) и после (частицы).
    void prepare(Entry& entry, float stepSeconds, float airDensity, const WindSystem* wind);
    void collect(Entry& entry);
    // Мировые матрицы суставов сейчас; ушедший якорь - на последнем месте.
    std::vector<Mat4> jointWorlds(const Entry& entry) const;
    // Скиннинг суставов в их текущем положении; twice - и прошлое положение
    // тоже (без протяжки закреплённых частиц через шаг).
    void skin(Entry& entry, bool twice);
    // Частицы в мире сейчас.
    std::vector<Vec3> particles(const Entry& entry) const;
    const Entry* entryOf(const SoftBody& body) const;

    Scene& m_scene;
    JPH::PhysicsSystem& m_system;
    PhysicsBodies& m_bodies;
    PhysicsMaterialCache& m_materials;
    ClothBindingCache& m_bindings;
    JPH::TempAllocator& m_allocator;
    // По ID компонентов: тела строятся в устойчивом порядке.
    std::map<ComponentId, Entry> m_entries;
    // По ID тел Jolt; перед шагом пишет главный поток, во время шага потоки
    // Jolt только читают.
    std::unordered_map<std::uint32_t, Filter> m_filters;
    // Тела в просмотре редактора и накопленное время его шагов.
    std::set<ComponentId> m_previews;
    float m_previewTime = 0.0f;
};

} // namespace yqlora
