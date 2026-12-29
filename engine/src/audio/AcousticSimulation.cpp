#include "yqlora/audio/AcousticSimulation.hpp"

#include "yqlora/audio/AcousticProbeData.hpp"
#include "yqlora/audio/AcousticScene.hpp"
#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/audio/AudioSettings.hpp"
#include "yqlora/core/Log.hpp"

#include <phonon.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <tuple>
#include <vector>

namespace yqlora {

namespace {

// Как часто поток пересчитывает отклик: отзвук меняется, пока слушатель
// идёт из комнаты в зал, но не от кадра к кадру.
constexpr std::chrono::milliseconds kSimulationInterval{250};
// Геометрия строится заново не чаще: неподвижное тело, которое двигает
// скрипт, не перестраивает сцену каждый кадр.
constexpr std::chrono::milliseconds kGeometryInterval{1000};
IPLVector3 toIpl(const Vec3& v)
{
    return {v.x, v.y, v.z};
}

// Слои запечённых проб: отзвук вокруг слушателя и пути между пробами.
constexpr IPLBakedDataIdentifier kBakedReverb{IPL_BAKEDDATATYPE_REFLECTIONS, IPL_BAKEDDATAVARIATION_REVERB, {}};
constexpr IPLBakedDataIdentifier kBakedPaths{IPL_BAKEDDATATYPE_PATHING, IPL_BAKEDDATAVARIATION_DYNAMIC, {}};
// Звуков с путями сразу: столько же, сколько голосов, и источник отзвука.
constexpr int kMaxSources = kMaxVoices + 1;

// Пробы из байт файла; nullptr - Steam Audio их не прочёл.
IPLProbeBatch loadProbes(IPLContext context, const AcousticProbeData& data)
{
    IPLSerializedObjectSettings settings{};
    // Steam Audio только читает байты, хоть и просит изменяемый указатель.
    settings.data = const_cast<IPLbyte*>(data.batch.data());
    settings.size = data.batch.size();
    IPLSerializedObject serialized = nullptr;
    if (iplSerializedObjectCreate(context, &settings, &serialized) != IPL_STATUS_SUCCESS) {
        return nullptr;
    }
    IPLProbeBatch batch = nullptr;
    if (iplProbeBatchLoad(context, serialized, &batch) != IPL_STATUS_SUCCESS) {
        batch = nullptr;
    }
    iplSerializedObjectRelease(&serialized);
    if (batch) {
        iplProbeBatchCommit(batch);
    }

    return batch;
}

IPLCoordinateSpace3 spaceOf(const AudioEar& ear)
{
    return {toIpl(ear.right), toIpl(ear.up), toIpl(ear.forward), toIpl(ear.position)};
}

} // namespace

struct AcousticSimulation::State {
    // Источник путей одного звука. Добавляет и убирает его в симуляторе
    // поток (между расчётами), главный поток только просит.
    struct PathSource {
        IPLSource source = nullptr;
        Vec3 position{0.0f};
        bool added = false;
        bool removed = false;
        AroundPath around;
    };

    // Пробы, прочитанные из данных, и есть ли в них пути.
    struct LoadedProbes {
        std::shared_ptr<const AcousticProbeData> data;
        IPLProbeBatch batch = nullptr;
        bool paths = false;
    };

    const Acoustics* acoustics = nullptr;
    IPLContext context = nullptr;
    IPLSimulator simulator = nullptr;
    IPLSource source = nullptr;
    int irSize = 0;

    // Сцена, на которой считает симулятор, и треугольники следующей,
    // собранные главным потоком: сцену из них строит этот поток, кадр её не
    // ждёт. Под inputLock.
    AcousticSceneData current;
    std::optional<AcousticMesh> pendingMesh;
    // Подвижные меши. Главный поток: какие тела уже отданы и при какой
    // ревизии. Под inputLock: новые меши, ушедшие тела и положения. Поток:
    // подсцена тела и её экземпляр в current.
    std::map<std::uint64_t, bool> sentMoved;
    std::uint64_t movedRevision = 0;
    std::map<std::uint64_t, AcousticMesh> addedMoved;
    std::vector<std::uint64_t> removedMoved;
    std::map<std::uint64_t, Pose> movedPoses;
    struct MovedMesh {
        AcousticSceneData scene;
        IPLInstancedMesh instance = nullptr;
        Pose pose;
    };
    std::map<std::uint64_t, MovedMesh> moved;
    std::uint64_t geometryRevision = 0;
    bool hasGeometry = false;
    std::chrono::steady_clock::time_point geometryBuilt;

    // Расчёт и смена сцены не идут одновременно.
    std::mutex simulationLock;
    // Слушатель и сцена для потока - короткий замок главного потока.
    std::mutex inputLock;
    AudioEar listener;
    std::atomic<bool> responded{false};
    // Пробы, которые просит главный поток, и те, что сейчас в симуляторе;
    // прочитанные пробы - по данным, чтобы не читать их снова.
    std::shared_ptr<const AcousticProbeData> wantedProbes;
    const AcousticProbeData* activeProbes = nullptr;
    std::map<const AcousticProbeData*, LoadedProbes> loadedProbes;
    std::atomic<bool> bakedResponse{false};
    bool reflections = true;
    bool pathing = true;
    // Под inputLock: и запросы главного потока, и результаты потока.
    std::map<PathSourceId, PathSource> pathSources;
    PathSourceId nextPathSource = 1;

    std::mutex wakeLock;
    std::condition_variable wake;
    bool stopping = false;
    std::thread worker;

    ~State()
    {
        {
            std::lock_guard lock(wakeLock);
            stopping = true;
        }
        wake.notify_all();
        if (worker.joinable()) {
            worker.join();
        }
        if (source) {
            iplSourceRemove(source, simulator);
            iplSourceRelease(&source);
        }
        for (auto& [id, path] : pathSources) {
            if (path.added) {
                iplSourceRemove(path.source, simulator);
            }
            if (path.source) {
                iplSourceRelease(&path.source);
            }
        }
        for (auto& [data, loaded] : loadedProbes) {
            if (data == activeProbes) {
                iplSimulatorRemoveProbeBatch(simulator, loaded.batch);
            }
            if (loaded.batch) {
                iplProbeBatchRelease(&loaded.batch);
            }
        }
        if (simulator) {
            iplSimulatorRelease(&simulator);
        }
        for (auto& [id, mesh] : moved) {
            dropInstance(mesh);
            mesh.scene.release();
        }
        current.release();
    }

    // Экземпляр подсцены тела в current с положением pose.
    void placeInstance(MovedMesh& mesh, const Pose& pose)
    {
        if (!current.scene || !mesh.scene.scene) {
            return;
        }
        if (!mesh.instance) {
            IPLInstancedMeshSettings settings{mesh.scene.scene, matrixOf(pose)};
            if (iplInstancedMeshCreate(current.scene, &settings, &mesh.instance) != IPL_STATUS_SUCCESS) {
                mesh.instance = nullptr;

                return;
            }
            iplInstancedMeshAdd(mesh.instance, current.scene);
        } else {
            iplInstancedMeshUpdateTransform(mesh.instance, current.scene, matrixOf(pose));
        }
    }

    void dropInstance(MovedMesh& mesh)
    {
        if (mesh.instance) {
            if (current.scene) {
                iplInstancedMeshRemove(mesh.instance, current.scene);
            }
            iplInstancedMeshRelease(&mesh.instance);
        }
    }

    static IPLMatrix4x4 matrixOf(const Pose& pose)
    {
        const Mat4 world = glm::translate(Mat4(1.0f), pose.position) * glm::mat4_cast(pose.rotation);
        IPLMatrix4x4 matrix{};
        for (int row = 0; row < 4; ++row) {
            for (int column = 0; column < 4; ++column) {
                matrix.elements[row][column] = world[column][row];
            }
        }

        return matrix;
    }

    // Новые, ушедшие и сдвинутые подвижные меши - в current; true - сцену
    // надо закоммитить.
    bool syncMoved(
        std::map<std::uint64_t, AcousticSceneData>& built,
        const std::vector<std::uint64_t>& removed,
        const std::map<std::uint64_t, Pose>& poses
    )
    {
        bool changed = false;
        for (const std::uint64_t id : removed) {
            if (const auto found = moved.find(id); found != moved.end()) {
                dropInstance(found->second);
                found->second.scene.release();
                moved.erase(found);
                changed = true;
            }
        }
        for (auto& [id, scene] : built) {
            MovedMesh& mesh = moved[id];
            dropInstance(mesh);
            mesh.scene.release();
            mesh.scene = scene;
        }
        for (const auto& [id, pose] : poses) {
            const auto found = moved.find(id);
            if (found != moved.end() && (!found->second.instance || found->second.pose != pose)) {
                placeInstance(found->second, pose);
                found->second.pose = pose;
                changed = true;
            }
        }

        return changed;
    }

    void step()
    {
        std::lock_guard simulation(simulationLock);
        std::optional<AcousticMesh> mesh;
        std::map<std::uint64_t, AcousticMesh> addedMeshes;
        std::vector<std::uint64_t> removed;
        std::map<std::uint64_t, Pose> poses;
        {
            std::lock_guard input(inputLock);
            mesh.swap(pendingMesh);
            addedMeshes.swap(addedMoved);
            removed.swap(removedMoved);
            poses = movedPoses;
        }
        AcousticSceneData built;
        if (mesh) {
            built = buildAcousticScene(*acoustics, *mesh);
        }
        std::map<std::uint64_t, AcousticSceneData> builtMoved;
        for (const auto& [id, local] : addedMeshes) {
            builtMoved[id] = buildAcousticScene(*acoustics, local);
        }
        AudioEar ear;
        bool runReflections = false;
        bool runPaths = false;
        {
            std::lock_guard input(inputLock);
            ear = listener;
            bool changed = switchProbes(wantedProbes);
            if (built.scene) {
                // Экземпляры подвижных мешей живут в сцене: в новой - заново.
                for (auto& [id, moving] : moved) {
                    dropInstance(moving);
                }
                iplSimulatorSetScene(simulator, built.scene);
                current.release();
                current = built;
                changed = true;
            }
            if (syncMoved(builtMoved, removed, poses) && current.scene) {
                iplSceneCommit(current.scene);
                changed = true;
            }
            runReflections = reflections;
            runPaths = pathing && activeProbes && loadedProbes[activeProbes].paths;
            changed = syncPathSources(runPaths) || changed;
            if (changed) {
                iplSimulatorCommit(simulator);
            }
        }
        if (!current.scene) {
            return;
        }
        IPLSimulationSharedInputs shared{};
        shared.listener = spaceOf(ear);
        shared.numRays = kReverbRays;
        shared.numBounces = kReverbBounces;
        shared.duration = kReverbDuration;
        shared.order = kReverbOrder;
        shared.irradianceMinDistance = kIrradianceMinDistance;
        if (runReflections) {
            iplSimulatorSetSharedInputs(simulator, IPL_SIMULATIONFLAGS_REFLECTIONS, &shared);
            IPLSimulationInputs inputs{};
            inputs.flags = IPL_SIMULATIONFLAGS_REFLECTIONS;
            inputs.source = spaceOf(ear);
            std::fill(std::begin(inputs.reverbScale), std::end(inputs.reverbScale), 1.0f);
            inputs.hybridReverbTransitionTime = kHybridTransition;
            inputs.hybridReverbOverlapPercent = kHybridOverlap;
            inputs.baked = activeProbes ? IPL_TRUE : IPL_FALSE;
            inputs.bakedDataIdentifier = kBakedReverb;
            iplSourceSetInputs(source, IPL_SIMULATIONFLAGS_REFLECTIONS, &inputs);
            iplSimulatorRunReflections(simulator);
            bakedResponse = activeProbes != nullptr;
            responded = true;
        }
        if (runPaths) {
            simulatePaths(shared);
        }
    }

    // Под inputLock, между расчётами: убранные источники путей уходят,
    // новые встают в симулятор, если пути считаются. true - что-то поменялось.
    bool syncPathSources(bool runPaths)
    {
        bool changed = false;
        for (auto it = pathSources.begin(); it != pathSources.end();) {
            PathSource& path = it->second;
            const bool keep = !path.removed && runPaths;
            if (path.added && !keep) {
                iplSourceRemove(path.source, simulator);
                path.added = false;
                path.around = {};
                changed = true;
            } else if (!path.added && keep && path.source) {
                iplSourceAdd(path.source, simulator);
                path.added = true;
                changed = true;
            }
            if (path.removed) {
                if (path.source) {
                    iplSourceRelease(&path.source);
                }
                it = pathSources.erase(it);
            } else {
                ++it;
            }
        }

        return changed;
    }

    void simulatePaths(IPLSimulationSharedInputs& shared)
    {
        const IPLProbeBatch batch = loadedProbes[activeProbes].batch;
        {
            std::lock_guard input(inputLock);
            for (auto& [id, path] : pathSources) {
                if (!path.added) {
                    continue;
                }
                IPLSimulationInputs inputs{};
                inputs.flags = IPL_SIMULATIONFLAGS_PATHING;
                inputs.source = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, toIpl(path.position)};
                inputs.pathingProbes = batch;
                inputs.visRadius = kPathVisRadius;
                inputs.visThreshold = kPathVisThreshold;
                inputs.visRange = kPathVisRange;
                inputs.pathingOrder = kPathOrder;
                inputs.enableValidation = IPL_TRUE;
                inputs.findAlternatePaths = IPL_TRUE;
                iplSourceSetInputs(path.source, IPL_SIMULATIONFLAGS_PATHING, &inputs);
            }
        }
        iplSimulatorSetSharedInputs(simulator, IPL_SIMULATIONFLAGS_PATHING, &shared);
        iplSimulatorRunPathing(simulator);
        std::lock_guard input(inputLock);
        for (auto& [id, path] : pathSources) {
            if (!path.added) {
                continue;
            }
            IPLSimulationOutputs outputs{};
            iplSourceGetOutputs(path.source, IPL_SIMULATIONFLAGS_PATHING, &outputs);
            AroundPath around;
            std::copy(std::begin(outputs.pathing.eqCoeffs), std::end(outputs.pathing.eqCoeffs), around.eq.begin());
            if (outputs.pathing.shCoeffs) {
                std::copy_n(outputs.pathing.shCoeffs, kAroundChannels, around.directions.begin());
            }
            // Без путей Steam Audio отдаёт полосы 1 и нулевые направления:
            // найден обход, если у него есть громкость (нулевая гармоника).
            around.found = around.directions[0] > 0.0f;
            path.around = around.found ? around : AroundPath{};
        }
    }

    // Под simulationLock и inputLock. true - пробы поменялись.
    bool switchProbes(const std::shared_ptr<const AcousticProbeData>& wanted)
    {
        if (wanted.get() == activeProbes) {
            return false;
        }
        if (activeProbes) {
            iplSimulatorRemoveProbeBatch(simulator, loadedProbes[activeProbes].batch);
            activeProbes = nullptr;
        }
        if (wanted) {
            auto [found, added] = loadedProbes.try_emplace(wanted.get());
            LoadedProbes& loaded = found->second;
            if (added) {
                loaded.data = wanted;
                loaded.batch = loadProbes(context, *wanted);
                if (loaded.batch) {
                    IPLBakedDataIdentifier paths = kBakedPaths;
                    loaded.paths = iplProbeBatchGetDataSize(loaded.batch, &paths) > 0;
                } else {
                    log::warn("Steam Audio: the baked acoustic probes are not read, the reverb is computed live");
                }
            }
            if (loaded.batch) {
                iplSimulatorAddProbeBatch(simulator, loaded.batch);
                activeProbes = wanted.get();
            }
        }

        return true;
    }

    void run()
    {
        std::unique_lock lock(wakeLock);
        while (!stopping) {
            lock.unlock();
            step();
            lock.lock();
            wake.wait_for(lock, kSimulationInterval, [this] {
                return stopping;
            });
        }
    }
};

AcousticSimulation::AcousticSimulation(const Acoustics& acoustics)
    : m_state(std::make_unique<State>())
{
    State& state = *m_state;
    if (!acoustics.ready()) {
        return;
    }
    state.acoustics = &acoustics;
    state.context = acoustics.context();
    state.irSize = static_cast<int>(kReverbDuration * static_cast<float>(acoustics.sampleRate()));
    IPLSimulationSettings settings{};
    settings.flags = static_cast<IPLSimulationFlags>(IPL_SIMULATIONFLAGS_REFLECTIONS | IPL_SIMULATIONFLAGS_PATHING);
    settings.sceneType = static_cast<IPLSceneType>(acousticSceneType(acoustics));
    settings.reflectionType = IPL_REFLECTIONEFFECTTYPE_HYBRID;
    settings.maxNumRays = kReverbRays;
    settings.numDiffuseSamples = kDiffuseSamples;
    settings.maxDuration = kReverbDuration;
    settings.maxOrder = kReverbOrder;
    settings.maxNumSources = kMaxSources;
    settings.numVisSamples = kPathVisSamples;
    settings.numThreads = 1;
    settings.samplingRate = static_cast<IPLint32>(acoustics.sampleRate());
    settings.frameSize = acoustics.frameSize();
    IPLSourceSettings sourceSettings{IPL_SIMULATIONFLAGS_REFLECTIONS};
    if (iplSimulatorCreate(state.context, &settings, &state.simulator) != IPL_STATUS_SUCCESS) {
        state.simulator = nullptr;
        log::warn("Steam Audio: the reflection simulator did not start, there is no reverb from the geometry");

        return;
    }
    if (iplSourceCreate(state.simulator, &sourceSettings, &state.source) != IPL_STATUS_SUCCESS) {
        state.source = nullptr;

        return;
    }
    iplSourceAdd(state.source, state.simulator);
    iplSimulatorCommit(state.simulator);
    state.worker = std::thread([&state] {
        state.run();
    });
}

AcousticSimulation::~AcousticSimulation() = default;

bool AcousticSimulation::valid() const
{
    return m_state->source != nullptr;
}

void AcousticSimulation::setGeometry(std::uint64_t revision, const TriangleSource& collect, bool immediately)
{
    State& state = *m_state;
    if (!valid() || (state.hasGeometry && revision == state.geometryRevision)) {
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (state.hasGeometry && !immediately && now - state.geometryBuilt < kGeometryInterval) {
        return;
    }
    state.geometryBuilt = now;
    state.geometryRevision = revision;
    state.hasGeometry = true;
    AcousticMesh mesh = collectAcousticMesh(collect);
    std::lock_guard input(state.inputLock);
    state.pendingMesh = std::move(mesh);
}

void AcousticSimulation::setMovedBodies(
    std::uint64_t revision,
    std::span<const MovedBody> bodies,
    const MovedTriangles& collect
)
{
    State& state = *m_state;
    if (!valid()) {
        return;
    }
    // Другая ревизия: тела могли перестроиться - меши всех заново.
    if (revision != state.movedRevision) {
        state.sentMoved.clear();
        state.movedRevision = revision;
    }
    std::map<std::uint64_t, AcousticMesh> added;
    std::map<std::uint64_t, Pose> poses;
    for (const MovedBody& body : bodies) {
        if (!state.sentMoved.contains(body.id)) {
            added[body.id] = collectAcousticMesh([&](const auto& visit) {
                collect(body.id, visit);
            });
        }
        poses[body.id] = body.pose;
    }
    std::vector<std::uint64_t> removed;
    for (auto it = state.sentMoved.begin(); it != state.sentMoved.end();) {
        if (!poses.contains(it->first)) {
            removed.push_back(it->first);
            it = state.sentMoved.erase(it);
        } else {
            ++it;
        }
    }
    for (const auto& [id, unused] : added) {
        state.sentMoved[id] = true;
    }
    std::lock_guard input(state.inputLock);
    for (auto& [id, mesh] : added) {
        state.addedMoved[id] = std::move(mesh);
    }
    state.removedMoved.insert(state.removedMoved.end(), removed.begin(), removed.end());
    state.movedPoses = std::move(poses);
}

void AcousticSimulation::setListener(const AudioEar& ear)
{
    std::lock_guard input(m_state->inputLock);
    m_state->listener = ear;
}

void AcousticSimulation::setEnabled(bool reflections, bool pathing)
{
    std::lock_guard input(m_state->inputLock);
    m_state->reflections = reflections;
    m_state->pathing = pathing;
}

AcousticSimulation::PathSourceId AcousticSimulation::addPathSource()
{
    State& state = *m_state;
    if (!valid()) {
        return 0;
    }
    IPLSourceSettings settings{IPL_SIMULATIONFLAGS_PATHING};
    IPLSource created = nullptr;
    if (iplSourceCreate(state.simulator, &settings, &created) != IPL_STATUS_SUCCESS) {
        return 0;
    }
    std::lock_guard input(state.inputLock);
    const PathSourceId id = state.nextPathSource++;
    state.pathSources[id].source = created;

    return id;
}

void AcousticSimulation::removePathSource(PathSourceId id)
{
    std::lock_guard input(m_state->inputLock);
    if (const auto found = m_state->pathSources.find(id); found != m_state->pathSources.end()) {
        found->second.removed = true;
    }
}

void AcousticSimulation::setPathSource(PathSourceId id, const Vec3& position)
{
    std::lock_guard input(m_state->inputLock);
    if (const auto found = m_state->pathSources.find(id); found != m_state->pathSources.end()) {
        found->second.position = position;
    }
}

AroundPath AcousticSimulation::around(PathSourceId id) const
{
    std::lock_guard input(m_state->inputLock);
    const auto found = m_state->pathSources.find(id);

    return found == m_state->pathSources.end() ? AroundPath{} : found->second.around;
}

void AcousticSimulation::setProbes(std::shared_ptr<const AcousticProbeData> probes)
{
    std::lock_guard input(m_state->inputLock);
    m_state->wantedProbes = std::move(probes);
}

bool AcousticSimulation::baked() const
{
    return m_state->bakedResponse;
}

ReverbResponse AcousticSimulation::response() const
{
    const State& state = *m_state;
    if (!valid() || !state.responded) {
        return {};
    }
    IPLSimulationOutputs outputs{};
    iplSourceGetOutputs(state.source, IPL_SIMULATIONFLAGS_REFLECTIONS, &outputs);
    ReverbResponse response{outputs.reflections.ir, state.irSize, kReverbChannels};
    std::copy(
        std::begin(outputs.reflections.reverbTimes),
        std::end(outputs.reflections.reverbTimes),
        response.reverbTimes
    );
    std::copy(std::begin(outputs.reflections.eq), std::end(outputs.reflections.eq), response.eq);
    response.delay = outputs.reflections.delay;

    return response;
}

void AcousticSimulation::simulateNow()
{
    if (valid()) {
        m_state->step();
    }
}

} // namespace yqlora
