#include "yqlora/audio/ProbeBake.hpp"

#include "yqlora/audio/AcousticSimulation.hpp"
#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"

#include <phonon.h>

#include <thread>

namespace yqlora {

namespace {

constexpr int kMatrixSize = 4;
// Проба в шаре такого радиуса задевает коллайдер - она внутри стены.
constexpr float kProbeInsideRadius = 0.05f;

// Пробы, которые Steam Audio держит, пока идёт запекание.
struct BakeHandles {
    IPLProbeBatch batch = nullptr;
    IPLSerializedObject saved = nullptr;

    ~BakeHandles()
    {
        if (saved) {
            iplSerializedObjectRelease(&saved);
        }
        if (batch) {
            iplProbeBatchRelease(&batch);
        }
    }
};

// Ход одного слоя: доля слоя в общем ходе (отзвук - первая половина, пути -
// вторая) и чем его оборвать.
struct ProgressContext {
    IPLContext context = nullptr;
    const std::atomic<bool>* cancel = nullptr;
    const std::function<void(float)>* progress = nullptr;
    float start = 0.0f;
    float share = 1.0f;
    void (*cancelBake)(IPLContext) = nullptr;
};

constexpr float kLayerShare = 0.5f;

void IPLCALL onProgress(IPLfloat32 fraction, void* userData)
{
    const auto& context = *static_cast<ProgressContext*>(userData);
    if (context.cancel->load()) {
        context.cancelBake(context.context);
    }
    if (*context.progress) {
        (*context.progress)(context.start + fraction * context.share);
    }
}

// Steam Audio хранит матрицу по строкам, glm - по столбцам.
IPLMatrix4x4 toIpl(const Mat4& matrix)
{
    IPLMatrix4x4 result{};
    for (int row = 0; row < kMatrixSize; ++row) {
        for (int column = 0; column < kMatrixSize; ++column) {
            result.elements[row][column] = matrix[column][row];
        }
    }

    return result;
}

} // namespace

std::vector<ProbePoint> placeProbes(
    const Acoustics& acoustics,
    const AcousticSceneData& scene,
    const ProbeBakeVolume& volume
)
{
    if (!acoustics.ready() || !scene.scene || volume.spacing <= 0.0f) {
        return {};
    }
    IPLProbeArray array = nullptr;
    if (iplProbeArrayCreate(acoustics.context(), &array) != IPL_STATUS_SUCCESS) {
        return {};
    }
    IPLProbeGenerationParams generation{};
    generation.type = IPL_PROBEGENERATIONTYPE_UNIFORMFLOOR;
    generation.spacing = volume.spacing;
    generation.height = volume.height;
    generation.transform = toIpl(volume.volume);
    iplProbeArrayGenerateProbes(array, scene.scene, &generation);
    std::vector<ProbePoint> probes(static_cast<std::size_t>(iplProbeArrayGetNumProbes(array)));
    for (std::size_t i = 0; i < probes.size(); ++i) {
        const IPLSphere sphere = iplProbeArrayGetProbe(array, static_cast<IPLint32>(i));
        probes[i] = {{sphere.center.x, sphere.center.y, sphere.center.z}, sphere.radius};
    }
    iplProbeArrayRelease(&array);

    return probes;
}

void dropProbesInside(std::vector<ProbePoint>& probes, PhysicsWorld& physics, LayerMask layers)
{
    std::erase_if(probes, [&](const ProbePoint& probe) {
        return !physics
                    .overlapSphere(
                        probe.center,
                        kProbeInsideRadius,
                        QueryFilter{.mask = layers, .includeTriggers = false, .ignore = {}}
                    )
                    .empty();
    });
}

std::optional<AcousticProbeData> bakeAcousticProbes(
    const Acoustics& acoustics,
    const AcousticSceneData& scene,
    std::span<const ProbePoint> probes,
    const std::atomic<bool>& cancel,
    const std::function<void(float)>& progress
)
{
    if (!acoustics.ready() || !scene.scene || probes.empty()) {
        return std::nullopt;
    }
    IPLContext context = acoustics.context();
    BakeHandles handles;
    if (iplProbeBatchCreate(context, &handles.batch) != IPL_STATUS_SUCCESS) {
        handles.batch = nullptr;

        return std::nullopt;
    }
    for (const ProbePoint& probe : probes) {
        iplProbeBatchAddProbe(handles.batch, {{probe.center.x, probe.center.y, probe.center.z}, probe.radius});
    }
    iplProbeBatchCommit(handles.batch);

    IPLReflectionsBakeParams bake{};
    bake.scene = scene.scene;
    bake.probeBatch = handles.batch;
    bake.sceneType = static_cast<IPLSceneType>(acousticSceneType(acoustics));
    bake.identifier = {IPL_BAKEDDATATYPE_REFLECTIONS, IPL_BAKEDDATAVARIATION_REVERB, {}};
    bake.bakeFlags = static_cast<IPLReflectionsBakeFlags>(
        IPL_REFLECTIONSBAKEFLAGS_BAKECONVOLUTION | IPL_REFLECTIONSBAKEFLAGS_BAKEPARAMETRIC
    );
    bake.numRays = kReverbRays;
    bake.numDiffuseSamples = kDiffuseSamples;
    bake.numBounces = kReverbBounces;
    bake.simulatedDuration = kReverbDuration;
    // Храним только то, что играет свёрткой: дальше хвост искусственный.
    bake.savedDuration = kHybridTransition;
    bake.order = kReverbOrder;
    bake.numThreads = static_cast<IPLint32>(std::max(1u, std::thread::hardware_concurrency()));
    bake.irradianceMinDistance = kIrradianceMinDistance;
    ProgressContext reverbProgress{context, &cancel, &progress, 0.0f, kLayerShare, iplReflectionsBakerCancelBake};
    iplReflectionsBakerBake(context, &bake, onProgress, &reverbProgress);
    if (cancel.load()) {
        return std::nullopt;
    }
    IPLPathBakeParams paths{};
    paths.scene = scene.scene;
    paths.probeBatch = handles.batch;
    paths.identifier = {IPL_BAKEDDATATYPE_PATHING, IPL_BAKEDDATAVARIATION_DYNAMIC, {}};
    paths.numSamples = kPathVisSamples;
    paths.radius = kPathVisRadius;
    paths.threshold = kPathVisThreshold;
    paths.visRange = kPathVisRange;
    paths.pathRange = kPathRange;
    paths.numThreads = bake.numThreads;
    ProgressContext pathProgress{context, &cancel, &progress, kLayerShare, kLayerShare, iplPathBakerCancelBake};
    iplPathBakerBake(context, &paths, onProgress, &pathProgress);
    if (cancel.load()) {
        return std::nullopt;
    }

    IPLSerializedObjectSettings settings{};
    if (iplSerializedObjectCreate(context, &settings, &handles.saved) != IPL_STATUS_SUCCESS) {
        handles.saved = nullptr;

        return std::nullopt;
    }
    iplProbeBatchSave(handles.batch, handles.saved);
    const IPLbyte* bytes = iplSerializedObjectGetData(handles.saved);
    AcousticProbeData data;
    data.probeCount = static_cast<int>(probes.size());
    data.batch.assign(bytes, bytes + iplSerializedObjectGetSize(handles.saved));

    return data;
}

} // namespace yqlora
