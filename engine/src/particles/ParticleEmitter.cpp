#include "yqlora/particles/ParticleEmitter.hpp"

#include "yqlora/particles/ParticleSimulation.hpp"
#include "yqlora/particles/ParticleSystem.hpp"
#include "yqlora/physics/PhysicsSettings.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/render/DecalSystem.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/splines/Spline.hpp"
#include "yqlora/wind/WindSystem.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <limits>
#include <optional>
#include <random>

namespace yqlora {

namespace {

Scene* sceneOf(const Component& component)
{
    return component.owner() ? component.owner()->scene() : nullptr;
}

ParticleSystem* systemOf(const Component& component)
{
    Scene* scene = sceneOf(component);

    return scene ? scene->system<ParticleSystem>() : nullptr;
}

// Зерно вложенного эмиттера index от зерна основного: свои числа у каждого,
// одни и те же при одном зерне.
std::uint64_t subSeed(std::uint64_t seed, std::size_t index)
{
    return seed + index + 1;
}

} // namespace

struct ParticleEmitter::SubEmitter {
    SubEmitterModule module;
    ResourceId effect = 0;
    std::uint64_t revision = 0;
    ParticleSimulation simulation;
};

ParticleEmitter::ParticleEmitter()
    : m_simulation(std::make_unique<ParticleSimulation>())
{
}

ParticleEmitter::~ParticleEmitter() = default;

void ParticleEmitter::setSimulationSpeed(float speed)
{
    m_simulationSpeed = std::max(speed, 0.0f);
}

ParticleFrame ParticleEmitter::frame() const
{
    ParticleFrame result;
    if (const auto* node = dynamic_cast<const Node3D*>(owner())) {
        result.nodeWorld = node->worldMatrix();
    }
    if (const Spline* spline = owner() ? owner()->getComponent<Spline>() : nullptr;
        spline && spline->segmentCount() > 0) {
        const Mat4 toNode = glm::inverse(result.nodeWorld);
        result.spline = [spline, toNode](float share) -> std::optional<ParticleShapePoint> {
            const float distance = spline->distanceAtFraction(share);

            return ParticleShapePoint{
                .position = Vec3(toNode * Vec4(spline->pointAt(distance), 1.0f)),
                .direction = glm::normalize(Mat3(toNode) * spline->upAt(distance)),
            };
        };
    }
    if (Scene* scene = sceneOf(*this)) {
        const PhysicsWorld* physics = scene->system<PhysicsWorld>();
        result.gravity = physics ? physics->gravity() : physicsSettingsOf(scene->services()).gravity();
        result.resources = &scene->services().resources();
        if (const WindSystem* wind = scene->system<WindSystem>(); wind && !wind->zones().empty()) {
            result.wind = [wind](const Vec3& point) {
                return wind->velocityAt(point);
            };
        }
        if (PhysicsWorld* world = scene->system<PhysicsWorld>()) {
            result.raycast = [world](const Vec3& from, const Vec3& to, LayerMask mask) -> std::optional<ParticleHit> {
                const Vec3 path = to - from;
                const float length = glm::length(path);
                if (length <= 0.0f) {
                    return std::nullopt;
                }
                QueryFilter filter;
                filter.mask = mask;
                const auto hit = world->raycast(from, path, length, filter);
                if (!hit) {
                    return std::nullopt;
                }

                return ParticleHit{.point = hit->point, .normal = hit->normal};
            };
        }
    }

    return result;
}

void ParticleEmitter::refreshProgram()
{
    Scene* scene = sceneOf(*this);
    const LoadedData<ParticleEffectData> data = scene && m_effect.id != 0
                                                    ? scene->services().resources().get<ParticleEffectData>(m_effect.id)
                                                    : LoadedData<ParticleEffectData>{};
    refreshSubEmitters(data.data);
    if (m_effect.id == m_programEffect && data.revision == m_programRevision) {
        return;
    }
    m_collisionDecals = data ? collisionDecals(*data.data) : std::nullopt;
    m_programEffect = m_effect.id;
    m_programRevision = data.revision;
    m_simulation->setProgram(data ? compileParticleEffect(*data.data) : ParticleProgram{});
}

void ParticleEmitter::refreshSubEmitters(const ParticleEffectData* effect)
{
    std::vector<SubEmitterModule> modules;
    if (effect) {
        for (const ParticleModule& module : effect->modules) {
            if (module.enabled && module.type == SubEmitterModule::kModuleName && module.unknownSource.empty()
                && module.fields.fields.size() == recordProperty<SubEmitterModule>().fields().size()) {
                modules.push_back(PropertyStorage<SubEmitterModule>::load(module.fields));
            }
        }
    }
    m_subEmitters.resize(modules.size());
    Scene* scene = sceneOf(*this);
    for (std::size_t i = 0; i < modules.size(); ++i) {
        if (!m_subEmitters[i]) {
            m_subEmitters[i] = std::make_unique<SubEmitter>();
            m_subEmitters[i]->simulation.reset(subSeed(m_seedUsed, i));
        }
        SubEmitter& sub = *m_subEmitters[i];
        sub.module = modules[i];
        const LoadedData<ParticleEffectData> data = scene && sub.module.effect.id != 0
                                                        ? scene->services().resources().get<ParticleEffectData>(
                                                              sub.module.effect.id
                                                          )
                                                        : LoadedData<ParticleEffectData>{};
        if (sub.effect == sub.module.effect.id && sub.revision == data.revision) {
            continue;
        }
        sub.effect = sub.module.effect.id;
        sub.revision = data.revision;
        ParticleProgram program = data ? compileParticleEffect(*data.data) : ParticleProgram{};
        // Частицы рождаются в точках мира; свои вложенные эмиттеры
        // вложенного эффекта не работают (один уровень).
        program.space = ParticleSpace::World;
        program.recordsEvents = false;
        sub.simulation.setProgram(std::move(program));
    }
}

void ParticleEmitter::advanceSubEmitters(float deltaSeconds, const ParticleFrame& frame)
{
    ParticleFrame world = frame;
    world.nodeWorld = Mat4(1.0f);
    for (const std::unique_ptr<SubEmitter>& sub : m_subEmitters) {
        sub->simulation.step(deltaSeconds, world);
        for (const ParticleEvent& event : m_simulation->events()) {
            if (event.kind == sub->module.event) {
                sub->simulation
                    .emitAt(sub->module.count, event.position, event.velocity * sub->module.inheritVelocity, world);
            }
        }
    }
}

std::vector<ParticleEmitter::SubParticles> ParticleEmitter::subParticles() const
{
    std::vector<SubParticles> result;
    for (const std::unique_ptr<SubEmitter>& sub : m_subEmitters) {
        result.push_back({.effect = sub->effect, .simulation = &sub->simulation});
    }

    return result;
}

void ParticleEmitter::play()
{
    refreshProgram();
    const std::uint64_t seed = m_seed != 0 ? static_cast<std::uint64_t>(static_cast<std::uint32_t>(m_seed))
                                           : std::random_device{}();
    m_seedUsed = seed;
    m_decalRandom = Random(seed);
    // Запас полный: первые удары сразу оставляют следы (spawnDecals срежет до предела).
    m_decalAllowance = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i < m_subEmitters.size(); ++i) {
        m_subEmitters[i]->simulation.reset(subSeed(seed, i));
    }
    m_simulation->play(seed, m_prewarm, frame());
}

void ParticleEmitter::stop()
{
    m_simulation->stop();
}

void ParticleEmitter::clear()
{
    m_simulation->clear();
    for (const std::unique_ptr<SubEmitter>& sub : m_subEmitters) {
        sub->simulation.clear();
    }
}

void ParticleEmitter::emit(int count)
{
    refreshProgram();
    m_simulation->emit(count, frame());
}

bool ParticleEmitter::isPlaying() const
{
    return m_simulation->emitting();
}

bool ParticleEmitter::isAlive() const
{
    return m_simulation->alive() || std::ranges::any_of(m_subEmitters, [](const std::unique_ptr<SubEmitter>& sub) {
               return sub->simulation.alive();
           });
}

int ParticleEmitter::particleCount() const
{
    return static_cast<int>(m_simulation->particles().size());
}

const ParticleBuffer& ParticleEmitter::particles() const
{
    return m_simulation->particles();
}

Mat4 ParticleEmitter::particlesToWorld() const
{
    if (m_simulation->program().space == ParticleSpace::World) {
        return Mat4(1.0f);
    }
    const auto* node = dynamic_cast<const Node3D*>(owner());

    return node ? node->worldMatrix() : Mat4(1.0f);
}

const Bounds& ParticleEmitter::bounds() const
{
    return m_simulation->bounds();
}

void ParticleEmitter::advance(float deltaSeconds)
{
    refreshProgram();
    const ParticleFrame current = frame();
    const float step = deltaSeconds * m_simulationSpeed;
    m_simulation->step(step, current);
    advanceSubEmitters(step, current);
    spawnDecals(step);
}

void ParticleEmitter::spawnDecals(float deltaSeconds)
{
    if (!m_collisionDecals) {
        return;
    }
    const CollisionModule& module = *m_collisionDecals;
    // Разрешения копятся не больше чем на секунду: после затишья не сыплется пачка.
    m_decalAllowance = std::min(m_decalAllowance + module.decalsPerSecond * deltaSeconds, module.decalsPerSecond);
    Scene* scene = sceneOf(*this);
    DecalSystem* decals = scene ? scene->system<DecalSystem>() : nullptr;
    if (!decals) {
        return;
    }
    for (const ParticleEvent& event : m_simulation->events()) {
        if (event.kind != ParticleSubEvent::Collision || m_decalAllowance < 1.0f) {
            continue;
        }
        if (module.decalChance < 1.0f && m_decalRandom.unit() >= module.decalChance) {
            continue;
        }
        m_decalAllowance -= 1.0f;
        decals->spawn(
            module.decal,
            event.surface,
            event.normal,
            Vec3(module.decalSize),
            module.decalLifetime,
            {
                .angleDegrees = m_decalRandom.range(0.0f, math::kFullTurnDegrees),
                .replaceShare = module.decalReplaceShare,
            }
        );
    }
}

void ParticleEmitter::onStart()
{
    if (m_playOnStart) {
        play();
    }
}

void ParticleEmitter::onStop()
{
    m_simulation->stop();
    clear();
}

void ParticleEmitter::onEnterScene()
{
    if (ParticleSystem* system = systemOf(*this)) {
        system->add(*this);
    }
}

void ParticleEmitter::onExitScene()
{
    if (ParticleSystem* system = systemOf(*this)) {
        system->remove(*this);
    }
}

} // namespace yqlora
