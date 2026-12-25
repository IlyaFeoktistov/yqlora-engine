#include "yqlora/audio/ReverbSimulation.hpp"

#include "yqlora/audio/AcousticScene.hpp"
#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/audio/ReverbProbeData.hpp"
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

// Слой запечённых проб: отзвук вокруг слушателя.
constexpr IPLBakedDataIdentifier kBakedReverb{IPL_BAKEDDATATYPE_REFLECTIONS, IPL_BAKEDDATAVARIATION_REVERB, {}};

// Пробы из байт файла; nullptr - Steam Audio их не прочёл.
IPLProbeBatch loadProbes(IPLContext context, const ReverbProbeData& data)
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
    // Пробы, которые просит главный поток, и те, что сейчас в симуляторе;
    // прочитанные пробы - по данным, чтобы не читать их снова.
    std::shared_ptr<const ReverbProbeData> wantedProbes;
    const ReverbProbeData* activeProbes = nullptr;
    std::map<const ReverbProbeData*, std::pair<std::shared_ptr<const ReverbProbeData>, IPLProbeBatch>> loadedProbes;
    std::atomic<bool> bakedResponse{false};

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
        for (auto& [data, loaded] : loadedProbes) {
            if (data == activeProbes) {
                iplSimulatorRemoveProbeBatch(simulator, loaded.second);
            }
            if (loaded.second) {
                iplProbeBatchRelease(&loaded.second);
            }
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
            switchProbes(wantedProbes);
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
        inputs.baked = activeProbes ? IPL_TRUE : IPL_FALSE;
        inputs.bakedDataIdentifier = kBakedReverb;
        iplSourceSetInputs(source, IPL_SIMULATIONFLAGS_REFLECTIONS, &inputs);
        iplSimulatorRunReflections(simulator);
        bakedResponse = activeProbes != nullptr;
        responded = true;
    }

    // Под simulationLock и inputLock.
    void switchProbes(const std::shared_ptr<const ReverbProbeData>& wanted)
    {
        if (wanted.get() == activeProbes) {
            return;
        }
        if (activeProbes) {
            iplSimulatorRemoveProbeBatch(simulator, loadedProbes[activeProbes].second);
            activeProbes = nullptr;
        }
        if (wanted) {
            auto [found, added] = loadedProbes.try_emplace(wanted.get());
            if (added) {
                found->second = {wanted, loadProbes(context, *wanted)};
                if (!found->second.second) {
                    log::warn("Steam Audio: the baked reverb probes are not read, the reverb is computed live");
                }
            }
            if (found->second.second) {
                iplSimulatorAddProbeBatch(simulator, found->second.second);
                activeProbes = wanted.get();
            }
        }
        iplSimulatorCommit(simulator);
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
    AcousticSceneData built = buildAcousticScene(state.context, collect);
    std::lock_guard input(state.inputLock);
    state.pending.release();
    state.pending = built;
}

void ReverbSimulation::setListener(const AudioEar& ear)
{
    std::lock_guard input(m_state->inputLock);
    m_state->listener = ear;
}

void ReverbSimulation::setProbes(std::shared_ptr<const ReverbProbeData> probes)
{
    std::lock_guard input(m_state->inputLock);
    m_state->wantedProbes = std::move(probes);
}

bool ReverbSimulation::baked() const
{
    return m_state->bakedResponse;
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
