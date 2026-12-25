#include "yqlora/audio/ReverbBake.hpp"

#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/audio/ReverbSimulation.hpp"

#include <phonon.h>

#include <thread>

namespace yqlora {

namespace {

constexpr int kMatrixSize = 4;

// Пробы, которые Steam Audio держит, пока идёт запекание.
struct BakeHandles {
    IPLProbeArray array = nullptr;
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
        if (array) {
            iplProbeArrayRelease(&array);
        }
    }
};

struct ProgressContext {
    IPLContext context = nullptr;
    const std::atomic<bool>* cancel = nullptr;
    const std::function<void(float)>* progress = nullptr;
};

void IPLCALL onProgress(IPLfloat32 fraction, void* userData)
{
    const auto& context = *static_cast<ProgressContext*>(userData);
    if (context.cancel->load()) {
        iplReflectionsBakerCancelBake(context.context);
    }
    if (*context.progress) {
        (*context.progress)(fraction);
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

std::optional<ReverbProbeData> bakeReverbProbes(
    const Acoustics& acoustics,
    const AcousticSceneData& scene,
    const ReverbBakeVolume& volume,
    const std::atomic<bool>& cancel,
    const std::function<void(float)>& progress
)
{
    if (!acoustics.ready() || !scene.scene || volume.spacing <= 0.0f) {
        return std::nullopt;
    }
    IPLContext context = acoustics.context();
    BakeHandles handles;
    if (iplProbeArrayCreate(context, &handles.array) != IPL_STATUS_SUCCESS) {
        handles.array = nullptr;

        return std::nullopt;
    }
    IPLProbeGenerationParams generation{};
    generation.type = IPL_PROBEGENERATIONTYPE_UNIFORMFLOOR;
    generation.spacing = volume.spacing;
    generation.height = volume.height;
    generation.transform = toIpl(volume.volume);
    iplProbeArrayGenerateProbes(handles.array, scene.scene, &generation);
    const int probeCount = iplProbeArrayGetNumProbes(handles.array);
    if (probeCount == 0 || iplProbeBatchCreate(context, &handles.batch) != IPL_STATUS_SUCCESS) {
        handles.batch = nullptr;

        return std::nullopt;
    }
    iplProbeBatchAddProbeArray(handles.batch, handles.array);
    iplProbeBatchCommit(handles.batch);

    IPLReflectionsBakeParams bake{};
    bake.scene = scene.scene;
    bake.probeBatch = handles.batch;
    bake.sceneType = IPL_SCENETYPE_DEFAULT;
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
    ProgressContext progressContext{context, &cancel, &progress};
    iplReflectionsBakerBake(context, &bake, onProgress, &progressContext);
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
    ReverbProbeData data;
    data.probeCount = probeCount;
    data.batch.assign(bytes, bytes + iplSerializedObjectGetSize(handles.saved));

    return data;
}

} // namespace yqlora
