#include "yqlora/particles/ParticleSimulation.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/matrix.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace yqlora {

namespace {

constexpr Vec3 kDefaultDirection{0.0f, 1.0f, 0.0f};
// Шаг предпрогрева: мельче не нужно (частицы ещё не видны), крупнее -
// заметно грубее кривые и вспышки.
constexpr float kPrewarmStep = 1.0f / 30.0f;
// Новые частицы отрезка рождаются посередине своих долей отрезка: k-я из n -
// в (k + 0.5) / n.
constexpr float kBirthCenter = 0.5f;
// Угол квадрата частицы со стороной s отстоит от центра на s * sqrt(2) / 2,
// как его ни поверни.
constexpr float kQuadReach = 0.70710678f;
constexpr std::size_t kBoxCorners = 8;
// Бит номера угла коробки: взять у него max по оси, иначе min.
constexpr std::size_t kCornerX = 1;
constexpr std::size_t kCornerY = 2;
constexpr std::size_t kCornerZ = 4;

Vec3 translationOf(const Mat4& matrix)
{
    return Vec3(matrix[3]);
}

// Тяготение в пространстве эффекта: в осях узла у Local.
Vec3 gravityIn(ParticleSpace space, const ParticleFrame& frame)
{
    if (space == ParticleSpace::World) {
        return frame.gravity;
    }
    const glm::mat3 axes(frame.nodeWorld);
    if (glm::determinant(axes) == 0.0f) {
        return Vec3(0.0f);
    }

    return glm::inverse(axes) * frame.gravity;
}

// Из пространства частиц в мир: единичная у World, мир узла у Local.
Mat4 particlesToWorld(ParticleSpace space, const ParticleFrame& frame)
{
    return space == ParticleSpace::World ? Mat4(1.0f) : frame.nodeWorld;
}

float largestScale(const Mat4& matrix)
{
    return std::max({glm::length(Vec3(matrix[0])), glm::length(Vec3(matrix[1])), glm::length(Vec3(matrix[2]))});
}

} // namespace

std::optional<CollisionModule> collisionDecals(const ParticleEffectData& effect)
{
    for (const ParticleModule& module : effect.modules) {
        if (module.enabled && module.type == CollisionModule::kModuleName && module.unknownSource.empty()) {
            const auto collision = std::static_pointer_cast<const CollisionModule>(
                findParticleModuleType(module.type)->decode(module.fields)
            );
            if (collision->decal.id != 0) {
                return *collision;
            }
        }
    }

    return std::nullopt;
}

ParticleProgram compileParticleEffect(const ParticleEffectData& effect)
{
    const ParticleEffectData clean = sanitized(effect);
    ParticleProgram program{
        .duration = clean.duration,
        .loop = clean.loop,
        .maxParticles = clean.maxParticles,
        .space = clean.space,
        .sheetGrid = Vec2(1.0f),
        .steps = {},
    };
    for (const ParticleModule& module : clean.modules) {
        if (module.enabled && module.type == SubEmitterModule::kModuleName && module.unknownSource.empty()) {
            program.recordsEvents = true;
        }
    }
    // Удары, оставляющие декали, эмиттер узнаёт из событий.
    if (collisionDecals(clean)) {
        program.recordsEvents = true;
    }
    for (const ParticleModule& module : clean.modules) {
        if (module.enabled && module.type == SpriteSheetModule::kModuleName && module.unknownSource.empty()) {
            const auto sheet = std::static_pointer_cast<const SpriteSheetModule>(
                findParticleModuleType(module.type)->decode(module.fields)
            );
            program.sheetGrid = Vec2(std::max(sheet->columns, 1), std::max(sheet->rows, 1));
            break;
        }
    }
    for (const ParticleModuleType& type : particleModuleTypes()) {
        for (const ParticleModule& module : clean.modules) {
            if (module.enabled && module.unknownSource.empty() && module.type == type.name) {
                program.steps.push_back({.type = &type, .module = type.decode(module.fields)});
            }
        }
    }

    return program;
}

void ParticleSimulation::setProgram(ParticleProgram program)
{
    m_program = std::move(program);
    m_carries.assign(m_program.steps.size(), {});
}

void ParticleSimulation::play(std::uint64_t seed, bool prewarm, const ParticleFrame& frame)
{
    m_random = Random(seed);
    m_time = 0.0f;
    m_elapsed = 0.0f;
    m_emitting = true;
    m_carries.assign(m_program.steps.size(), {});
    m_lastWorld = frame.nodeWorld;
    m_hasLastWorld = true;
    if (prewarm && m_program.loop) {
        for (float left = m_program.duration; left > 0.0f && m_emitting; left -= kPrewarmStep) {
            step(std::min(left, kPrewarmStep), frame);
        }
    }
    updateBounds(frame);
}

void ParticleSimulation::clear()
{
    m_particles.clear();
}

void ParticleSimulation::reset(std::uint64_t seed)
{
    m_random = Random(seed);
    m_time = 0.0f;
    m_elapsed = 0.0f;
    m_emitting = false;
    m_carries.assign(m_program.steps.size(), {});
}

void ParticleSimulation::emit(int count, const ParticleFrame& frame)
{
    m_events.clear();
    const float now = m_time / m_program.duration;
    spawn(count, {.effectFrom = now, .effectTo = now}, frame);
    updateBounds(frame);
}

void ParticleSimulation::emitAt(int count, const Vec3& position, const Vec3& velocity, const ParticleFrame& frame)
{
    ParticleFrame at = frame;
    at.nodeWorld = glm::translate(Mat4(1.0f), position);
    const std::size_t first = m_particles.size();
    const float now = m_time / m_program.duration;
    spawn(count, {.effectFrom = now, .effectTo = now}, at);
    const Vec3 added = m_program.space == ParticleSpace::World ? velocity : Vec3(0.0f);
    for (std::size_t i = first; i < m_particles.size(); ++i) {
        m_particles.velocities[i] += added;
    }
    updateBounds(frame);
}

void ParticleSimulation::step(float deltaSeconds, const ParticleFrame& frame)
{
    if (deltaSeconds <= 0.0f) {
        return;
    }
    m_events.clear();
    const Mat4 toWorld = particlesToWorld(m_program.space, frame);
    // С конца: на место умершей встаёт последняя, а она уже прошла.
    for (std::size_t i = m_particles.size(); i-- > 0;) {
        m_particles.ages[i] += deltaSeconds;
        if (m_particles.ages[i] >= m_particles.lifetimes[i]) {
            if (m_program.recordsEvents) {
                m_events.push_back({
                    .kind = ParticleSubEvent::Death,
                    .position = Vec3(toWorld * Vec4(m_particles.positions[i], 1.0f)),
                    .velocity = glm::mat3(toWorld) * m_particles.velocities[i],
                });
            }
            m_particles.remove(i);
        }
    }
    m_extraVelocities.assign(m_particles.size(), Vec3(0.0f));
    ParticleUpdate update{
        .particles = m_particles,
        .deltaSeconds = deltaSeconds,
        .gravity = gravityIn(m_program.space, frame),
        .extraVelocities = m_extraVelocities,
        .toWorld = toWorld,
        .raycast = frame.raycast ? &frame.raycast : nullptr,
        .events = m_program.recordsEvents ? &m_events : nullptr,
        .time = m_elapsed,
        .resources = frame.resources,
        .wind = frame.wind ? &frame.wind : nullptr,
    };
    m_elapsed += deltaSeconds;
    for (const ParticleProgram::Step& programStep : m_program.steps) {
        if (programStep.type->update) {
            programStep.type->update(programStep.module.get(), update);
        }
    }
    for (std::size_t i = 0; i < m_particles.size(); ++i) {
        m_particles.positions[i] += (m_particles.velocities[i] + m_extraVelocities[i]) * deltaSeconds;
    }
    if (m_emitting) {
        emitOver(deltaSeconds, frame);
    }
    m_lastWorld = frame.nodeWorld;
    m_hasLastWorld = true;
    updateBounds(frame);
}

void ParticleSimulation::emitOver(float deltaSeconds, const ParticleFrame& frame)
{
    const Vec3 lastPosition = m_hasLastWorld ? translationOf(m_lastWorld) : translationOf(frame.nodeWorld);
    const float distance = glm::length(translationOf(frame.nodeWorld) - lastPosition);
    float done = 0.0f;
    while (m_emitting && done < deltaSeconds) {
        const float left = deltaSeconds - done;
        const bool reachesEnd = m_time + left >= m_program.duration;
        const float end = reachesEnd ? m_program.duration : m_time + left;
        const float span = reachesEnd ? end - m_time : left;
        int count = 0;
        for (std::size_t i = 0; i < m_program.steps.size(); ++i) {
            const ParticleProgram::Step& programStep = m_program.steps[i];
            if (!programStep.type->emit) {
                continue;
            }
            ParticleEmit emit{
                .from = m_time,
                .to = end,
                .duration = m_program.duration,
                .distance = distance * span / deltaSeconds,
                .carry = m_carries[i],
                .random = m_random,
            };
            count += programStep.type->emit(programStep.module.get(), emit);
        }
        spawn(
            count,
            {
                .deltaSeconds = deltaSeconds,
                .birthFrom = done,
                .birthTo = done + span,
                .effectFrom = m_time / m_program.duration,
                .effectTo = end / m_program.duration,
            },
            frame
        );
        done += span;
        m_time = end;
        if (!reachesEnd) {
            break;
        }
        if (!m_program.loop) {
            m_emitting = false;
            break;
        }
        m_time = 0.0f;
    }
}

void ParticleSimulation::spawn(int count, const Birth& birth, const ParticleFrame& frame)
{
    const auto room = static_cast<int>(std::max<std::ptrdiff_t>(
        0,
        static_cast<std::ptrdiff_t>(m_program.maxParticles) - static_cast<std::ptrdiff_t>(m_particles.size())
    ));
    count = std::min(count, room);
    if (count <= 0) {
        return;
    }
    const std::size_t first = m_particles.size();
    const auto spawned = static_cast<std::size_t>(count);
    m_particles.grow(spawned);
    m_directions.assign(spawned, kDefaultDirection);
    m_speeds.assign(spawned, kDefaultParticleSpeed);
    m_effectTimes.resize(spawned);
    m_births.resize(spawned);
    for (std::size_t k = 0; k < spawned; ++k) {
        const float share = (static_cast<float>(k) + kBirthCenter) / static_cast<float>(spawned);
        m_births[k] = glm::mix(birth.birthFrom, birth.birthTo, share);
        m_effectTimes[k] = glm::mix(birth.effectFrom, birth.effectTo, share);
        const std::size_t i = first + k;
        m_particles.positions[i] = Vec3(0.0f);
        m_particles.ages[i] = birth.deltaSeconds - m_births[k];
        m_particles.lifetimes[i] = kDefaultParticleLifetime;
        m_particles.startSizes[i] = kDefaultParticleSize;
        m_particles.sizes[i] = kDefaultParticleSize;
        m_particles.rotations[i] = 0.0f;
        m_particles.startColors[i] = Vec4(1.0f);
        m_particles.colors[i] = Vec4(1.0f);
        m_particles.frames[i] = 0.0f;
        m_particles.seeds[i] = m_random.next();
    }
    ParticleSpawn spawnStep{
        .particles = m_particles,
        .first = first,
        .directions = m_directions,
        .speeds = m_speeds,
        .effectTimes = m_effectTimes,
        .random = m_random,
        .resources = frame.resources,
        .meshSurfaces = m_meshSurfaces,
        .spline = frame.spline ? &frame.spline : nullptr,
    };
    for (const ParticleProgram::Step& programStep : m_program.steps) {
        if (programStep.type->spawn) {
            programStep.type->spawn(programStep.module.get(), spawnStep);
        }
    }
    // Узел внутри шага - между прошлым и нынешним положением: частицы за
    // быстро летящим предметом ложатся ровным следом, а не пачками по кадрам.
    const Vec3 lastPosition = m_hasLastWorld ? translationOf(m_lastWorld) : translationOf(frame.nodeWorld);
    for (std::size_t k = 0; k < spawned; ++k) {
        const std::size_t i = first + k;
        Vec3 velocity = m_directions[k] * m_speeds[k];
        if (m_program.space == ParticleSpace::World) {
            Mat4 world = frame.nodeWorld;
            if (birth.deltaSeconds > 0.0f) {
                const float share = m_births[k] / birth.deltaSeconds;
                world[3] = Vec4(glm::mix(lastPosition, translationOf(frame.nodeWorld), share), 1.0f);
            }
            m_particles.positions[i] = Vec3(world * Vec4(m_particles.positions[i], 1.0f));
            velocity = glm::mat3(world) * velocity;
        }
        m_particles.velocities[i] = velocity;
        // Родилась раньше конца шага - уже пролетела часть пути.
        m_particles.positions[i] += velocity * m_particles.ages[i];
    }
    if (m_program.recordsEvents) {
        const Mat4 toWorld = particlesToWorld(m_program.space, frame);
        for (std::size_t i = first; i < m_particles.size(); ++i) {
            m_events.push_back({
                .kind = ParticleSubEvent::Birth,
                .position = Vec3(toWorld * Vec4(m_particles.positions[i], 1.0f)),
                .velocity = glm::mat3(toWorld) * m_particles.velocities[i],
            });
        }
    }
}

void ParticleSimulation::updateBounds(const ParticleFrame& frame)
{
    if (m_particles.empty()) {
        const Vec3 node = translationOf(frame.nodeWorld);
        m_bounds = {node, node};

        return;
    }
    Vec3 low = m_particles.positions[0];
    Vec3 high = low;
    float size = 0.0f;
    for (std::size_t i = 0; i < m_particles.size(); ++i) {
        low = glm::min(low, m_particles.positions[i]);
        high = glm::max(high, m_particles.positions[i]);
        size = std::max(size, m_particles.sizes[i]);
    }
    float reach = size * kQuadReach;
    if (m_program.space == ParticleSpace::Local) {
        // Углы коробки в осях узла - в мир, и коробка вокруг них.
        std::array<Vec3, kBoxCorners> corners{};
        for (std::size_t c = 0; c < kBoxCorners; ++c) {
            const Vec3 corner{
                (c & kCornerX) ? high.x : low.x,
                (c & kCornerY) ? high.y : low.y,
                (c & kCornerZ) ? high.z : low.z,
            };
            corners[c] = Vec3(frame.nodeWorld * Vec4(corner, 1.0f));
        }
        low = high = corners[0];
        for (const Vec3& corner : corners) {
            low = glm::min(low, corner);
            high = glm::max(high, corner);
        }
        reach *= largestScale(frame.nodeWorld);
    }
    m_bounds = {low - Vec3(reach), high + Vec3(reach)};
}

} // namespace yqlora
