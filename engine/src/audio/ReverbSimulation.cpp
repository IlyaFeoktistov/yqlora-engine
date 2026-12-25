#include "yqlora/audio/ReverbSimulation.hpp"

#include "yqlora/audio/AcousticMaterial.hpp"
#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/physics/PhysicsQuery.hpp"

#include <phonon.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iterator>
#include <map>
#include <mutex>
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
// Лучи от слушателя и сколько раз каждый отражается: больше - точнее хвост,
// дольше расчёт.
constexpr int kReverbRays = 4096;
constexpr int kReverbBounces = 16;
constexpr int kDiffuseSamples = 32;
// Амбисоника первого порядка: четыре канала направлений отклика.
constexpr int kReverbOrder = 1;
constexpr int kReverbChannels = (kReverbOrder + 1) * (kReverbOrder + 1);
// Ближе этого к поверхности энергия считается как на этом расстоянии, м.
constexpr float kIrradianceMinDistance = 1.0f;
// Смешанный отзвук: столько секунд отклика - точная свёртка, дальше -
// искусственный хвост по оценке затухания (лучи с ограниченным числом
// отражений сами длинный хвост не дотягивают), с перекрытием на стыке.
constexpr float kHybridTransition = 1.0f;
constexpr float kHybridOverlap = 0.25f;

IPLVector3 toIpl(const Vec3& v)
{
    return {v.x, v.y, v.z};
}

// Ключ материала сцены: одинаковые значения - один материал.
using MaterialKey = std::tuple<AcousticBands, float, AcousticBands>;

// Сцена Steam Audio с одним неподвижным мешем из треугольников мира.
struct AcousticSceneData {
    IPLScene scene = nullptr;
    IPLStaticMesh mesh = nullptr;

    void release()
    {
        if (mesh) {
            iplStaticMeshRelease(&mesh);
        }
        if (scene) {
            iplSceneRelease(&scene);
        }
    }
};

AcousticSceneData buildScene(IPLContext context, const ReverbSimulation::TriangleSource& collect)
{
    std::vector<IPLVector3> vertices;
    std::vector<IPLTriangle> triangles;
    std::vector<IPLint32> materialIndices;
    std::vector<IPLMaterial> materials;
    std::map<MaterialKey, IPLint32> known;
    collect([&](const StaticTriangle& triangle) {
        const AcousticMaterial acoustic = triangle.material ? acousticMaterialOf(*triangle.material)
                                                            : acousticMaterialOf(PhysicsMaterialData{});
        const MaterialKey key{acoustic.absorption, acoustic.scattering, acoustic.transmission};
        auto [found, added] = known.try_emplace(key, static_cast<IPLint32>(materials.size()));
        if (added) {
            IPLMaterial material{};
            std::copy(acoustic.absorption.begin(), acoustic.absorption.end(), material.absorption);
            material.scattering = acoustic.scattering;
            std::copy(acoustic.transmission.begin(), acoustic.transmission.end(), material.transmission);
            materials.push_back(material);
        }
        const auto base = static_cast<IPLint32>(vertices.size());
        for (const Vec3& corner : triangle.vertices) {
            vertices.push_back(toIpl(corner));
        }
        triangles.push_back({{base, base + 1, base + 2}});
        materialIndices.push_back(found->second);
    });

    AcousticSceneData data;
    IPLSceneSettings settings{};
    settings.type = IPL_SCENETYPE_DEFAULT;
    if (iplSceneCreate(context, &settings, &data.scene) != IPL_STATUS_SUCCESS) {
        data.scene = nullptr;

        return data;
    }
    if (!triangles.empty()) {
        IPLStaticMeshSettings mesh{};
        mesh.numVertices = static_cast<IPLint32>(vertices.size());
        mesh.numTriangles = static_cast<IPLint32>(triangles.size());
        mesh.numMaterials = static_cast<IPLint32>(materials.size());
        mesh.vertices = vertices.data();
        mesh.triangles = triangles.data();
        mesh.materialIndices = materialIndices.data();
        mesh.materials = materials.data();
        if (iplStaticMeshCreate(data.scene, &mesh, &data.mesh) == IPL_STATUS_SUCCESS) {
            iplStaticMeshAdd(data.mesh, data.scene);
        } else {
            data.mesh = nullptr;
            log::warn("Steam Audio: the world geometry is not taken, there is no reverb from it");
        }
    }
    iplSceneCommit(data.scene);

    return data;
}

IPLCoordinateSpace3 spaceOf(const AudioEar& ear)
{
    return {toIpl(ear.right), toIpl(ear.up), toIpl(ear.forward), toIpl(ear.position)};
}

} // namespace

struct ReverbSimulation::State {
    IPLContext context = nullptr;
    IPLSimulator simulator = nullptr;
    IPLSource source = nullptr;
    int irSize = 0;

    // Сцена, на которой считает симулятор, и следующая, построенная главным
    // потоком; меняются местами под simulationLock.
    AcousticSceneData current;
    AcousticSceneData pending;
    std::uint64_t geometryRevision = 0;
    bool hasGeometry = false;
    std::chrono::steady_clock::time_point geometryBuilt;

    // Расчёт и смена сцены не идут одновременно.
    std::mutex simulationLock;
    // Слушатель и сцена для потока - короткий замок главного потока.
    std::mutex inputLock;
    AudioEar listener;
    std::atomic<bool> responded{false};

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
        if (simulator) {
            iplSimulatorRelease(&simulator);
        }
        current.release();
        pending.release();
    }

    void step()
    {
        std::lock_guard simulation(simulationLock);
        AudioEar ear;
        {
            std::lock_guard input(inputLock);
            ear = listener;
            if (pending.scene) {
                iplSimulatorSetScene(simulator, pending.scene);
                iplSimulatorCommit(simulator);
                current.release();
                current = pending;
                pending = {};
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
        iplSimulatorSetSharedInputs(simulator, IPL_SIMULATIONFLAGS_REFLECTIONS, &shared);
        IPLSimulationInputs inputs{};
        inputs.flags = IPL_SIMULATIONFLAGS_REFLECTIONS;
        inputs.source = spaceOf(ear);
        std::fill(std::begin(inputs.reverbScale), std::end(inputs.reverbScale), 1.0f);
        inputs.hybridReverbTransitionTime = kHybridTransition;
        inputs.hybridReverbOverlapPercent = kHybridOverlap;
        iplSourceSetInputs(source, IPL_SIMULATIONFLAGS_REFLECTIONS, &inputs);
        iplSimulatorRunReflections(simulator);
        responded = true;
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

ReverbSimulation::ReverbSimulation(const Acoustics& acoustics)
    : m_state(std::make_unique<State>())
{
    State& state = *m_state;
    if (!acoustics.ready()) {
        return;
    }
    state.context = acoustics.context();
    state.irSize = static_cast<int>(kReverbDuration * static_cast<float>(acoustics.sampleRate()));
    IPLSimulationSettings settings{};
    settings.flags = IPL_SIMULATIONFLAGS_REFLECTIONS;
    settings.sceneType = IPL_SCENETYPE_DEFAULT;
    settings.reflectionType = IPL_REFLECTIONEFFECTTYPE_HYBRID;
    settings.maxNumRays = kReverbRays;
    settings.numDiffuseSamples = kDiffuseSamples;
    settings.maxDuration = kReverbDuration;
    settings.maxOrder = kReverbOrder;
    settings.maxNumSources = 1;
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

ReverbSimulation::~ReverbSimulation() = default;

bool ReverbSimulation::valid() const
{
    return m_state->source != nullptr;
}

void ReverbSimulation::setGeometry(std::uint64_t revision, const TriangleSource& collect)
{
    State& state = *m_state;
    if (!valid() || (state.hasGeometry && revision == state.geometryRevision)) {
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (state.hasGeometry && now - state.geometryBuilt < kGeometryInterval) {
        return;
    }
    state.geometryBuilt = now;
    state.geometryRevision = revision;
    state.hasGeometry = true;
    AcousticSceneData built = buildScene(state.context, collect);
    std::lock_guard input(state.inputLock);
    state.pending.release();
    state.pending = built;
}

void ReverbSimulation::setListener(const AudioEar& ear)
{
    std::lock_guard input(m_state->inputLock);
    m_state->listener = ear;
}

ReverbResponse ReverbSimulation::response() const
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

void ReverbSimulation::simulateNow()
{
    if (valid()) {
        m_state->step();
    }
}

} // namespace yqlora
