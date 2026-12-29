#include "yqlora/import/MeshOptimize.hpp"

#include <glm/geometric.hpp>
#include <meshoptimizer.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <unordered_map>

namespace yqlora {

namespace {

// Уровень строится, только если треугольников у него не больше этой доли
// от прошлого: иначе он почти не отличается, а рисуется вторым набором.
constexpr float kMinLodReduction = 0.9f;
// Ошибка упрощения в пикселях, при которой уровень ещё не отличить.
constexpr float kLodErrorPixels = 1.0f;
// Порог по ошибке не больше этого: уровень без ошибки (выброшены лишние
// треугольники плоскости) рисуется вместо основного, даже когда меш во
// весь экран.
constexpr float kMaxAutoScreenSize = 2.0f;
// Вес нормали против положения в упрощении: края и складки, где нормаль
// резко меняется, держатся дольше ровных мест.
constexpr float kNormalWeight = 0.5f;
// Перерисовку можно чуть ухудшить ради кэша вершин: на столько
// (рекомендация meshoptimizer).
constexpr float kOverdrawThreshold = 1.05f;

const float* positionsOf(const MeshData& mesh)
{
    return &mesh.vertices.front().position.x;
}

// Ключ точки по битам координат: копии вершины на шве развёртки и на стыке
// примитивов совпадают точно.
struct PositionKey {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;

    bool operator==(const PositionKey&) const = default;
};

struct PositionHash {
    std::size_t operator()(const PositionKey& key) const
    {
        constexpr std::size_t kPrimeY = 73856093;
        constexpr std::size_t kPrimeZ = 19349663;

        return key.x ^ (key.y * kPrimeY) ^ (key.z * kPrimeZ);
    }
};

PositionKey keyOf(const Vec3& position)
{
    return {
        std::bit_cast<std::uint32_t>(position.x),
        std::bit_cast<std::uint32_t>(position.y),
        std::bit_cast<std::uint32_t>(position.z)
    };
}

// Вершины на стыке подмешей (точка, которая есть в двух и больше подмешах):
// их упрощение не двигает, и подмеши не расходятся щелью.
std::vector<unsigned char> seamLocks(const MeshData& mesh)
{
    constexpr int kShared = -1;
    std::unordered_map<PositionKey, int, PositionHash> owners;
    for (std::size_t slot = 0; slot < mesh.submeshes.size(); ++slot) {
        const SubMesh& submesh = mesh.submeshes[slot];
        for (std::uint32_t i = 0; i < submesh.indexCount; ++i) {
            const PositionKey key = keyOf(mesh.vertices[mesh.indices[submesh.firstIndex + i]].position);
            const auto [found, added] = owners.try_emplace(key, static_cast<int>(slot));
            if (!added && found->second != static_cast<int>(slot)) {
                found->second = kShared;
            }
        }
    }
    std::vector<unsigned char> locks(mesh.vertices.size(), 0);
    for (std::size_t v = 0; v < mesh.vertices.size(); ++v) {
        const auto found = owners.find(keyOf(mesh.vertices[v].position));
        if (found != owners.end() && found->second == kShared) {
            locks[v] = meshopt_SimplifyVertex_Lock;
        }
    }

    return locks;
}

void optimizeRange(const MeshData& mesh, std::uint32_t* indices, std::size_t count)
{
    if (count == 0) {
        return;
    }
    meshopt_optimizeVertexCache(indices, indices, count, mesh.vertices.size());
    meshopt_optimizeOverdraw(
        indices,
        indices,
        count,
        positionsOf(mesh),
        mesh.vertices.size(),
        sizeof(Vertex),
        kOverdrawThreshold
    );
}

} // namespace

std::vector<LodSetting> defaultLodSettings()
{
    constexpr float kHalf = 0.5f;
    constexpr float kQuarter = 0.25f;
    constexpr float kEighth = 0.125f;

    return {{.keep = kHalf}, {.keep = kQuarter}, {.keep = kEighth}};
}

void generateLods(MeshData& mesh, std::span<const LodSetting> levels)
{
    mesh.lods.clear();
    if (mesh.indices.empty() || levels.empty()) {
        return;
    }
    const std::vector<unsigned char> locks = mesh.submeshes.size() > 1 ? seamLocks(mesh) : std::vector<unsigned char>{};
    const float normalWeights[] = {kNormalWeight, kNormalWeight, kNormalWeight};
    const float diameter = glm::length(mesh.bounds.max - mesh.bounds.min);
    std::size_t previousCount = mesh.indices.size();
    float previousScreenSize = std::numeric_limits<float>::max();
    for (const LodSetting& setting : levels) {
        MeshLod lod;
        float error = 0.0f;
        for (const SubMesh& submesh : mesh.submeshes) {
            // Хотя бы треугольник: иначе подмеш вдали пропал бы целиком.
            const std::size_t target = std::max<std::size_t>(
                                           static_cast<std::size_t>(
                                               static_cast<float>(submesh.indexCount / MeshData::kTriangleCorners)
                                               * std::clamp(setting.keep, 0.0f, 1.0f)
                                           ),
                                           1
                                       )
                                       * MeshData::kTriangleCorners;
            std::vector<std::uint32_t> simplified(submesh.indexCount);
            float submeshError = 0.0f;
            const std::size_t count = submesh.indexCount == 0
                                          ? 0
                                          : meshopt_simplifyWithAttributes(
                                                simplified.data(),
                                                mesh.indices.data() + submesh.firstIndex,
                                                submesh.indexCount,
                                                positionsOf(mesh),
                                                mesh.vertices.size(),
                                                sizeof(Vertex),
                                                &mesh.vertices.front().normal.x,
                                                sizeof(Vertex),
                                                normalWeights,
                                                std::size(normalWeights),
                                                locks.empty() ? nullptr : locks.data(),
                                                target,
                                                std::numeric_limits<float>::max(),
                                                meshopt_SimplifyErrorAbsolute | meshopt_SimplifyErrorClamped,
                                                &submeshError
                                            );
            lod.submeshes.push_back(
                {static_cast<std::uint32_t>(lod.indices.size()), static_cast<std::uint32_t>(count)}
            );
            lod.indices
                .insert(lod.indices.end(), simplified.begin(), simplified.begin() + static_cast<std::ptrdiff_t>(count));
            error = std::max(error, submeshError);
        }
        if (lod.indices.empty()
            || static_cast<float>(lod.indices.size()) > kMinLodReduction * static_cast<float>(previousCount)) {
            break;
        }
        const float automatic = error > 0.0f ? kLodErrorPixels * diameter / (error * kLodReferenceHeight)
                                             : kMaxAutoScreenSize;
        const float screenSize = setting.screenSize > 0.0f ? setting.screenSize
                                                           : std::min(automatic, kMaxAutoScreenSize);
        lod.screenSize = std::min(screenSize, previousScreenSize);
        previousCount = lod.indices.size();
        previousScreenSize = lod.screenSize;
        mesh.lods.push_back(std::move(lod));
    }
}

void appendLod(MeshData& mesh, const MeshData& level, float screenSize)
{
    const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
    if (!mesh.skin.empty() || !level.skin.empty()) {
        mesh.skin.resize(base);
        if (level.skin.size() == level.vertices.size()) {
            mesh.skin.insert(mesh.skin.end(), level.skin.begin(), level.skin.end());
        } else {
            mesh.skin.resize(base + level.vertices.size());
        }
    }
    mesh.vertices.insert(mesh.vertices.end(), level.vertices.begin(), level.vertices.end());

    std::vector<std::vector<std::uint32_t>> slots(std::max<std::size_t>(mesh.submeshes.size(), 1));
    for (const SubMesh& submesh : level.submeshes) {
        const auto same = std::ranges::find(mesh.submeshes, submesh.sourceMaterial, &SubMesh::sourceMaterial);
        const auto slot = same != mesh.submeshes.end() ? static_cast<std::size_t>(same - mesh.submeshes.begin()) : 0;
        for (std::uint32_t i = 0; i < submesh.indexCount; ++i) {
            slots[slot].push_back(base + level.indices[submesh.firstIndex + i]);
        }
    }
    MeshLod lod;
    lod.screenSize = screenSize;
    for (const std::vector<std::uint32_t>& indices : slots) {
        lod.submeshes.push_back(
            {static_cast<std::uint32_t>(lod.indices.size()), static_cast<std::uint32_t>(indices.size())}
        );
        lod.indices.insert(lod.indices.end(), indices.begin(), indices.end());
    }
    mesh.lods.push_back(std::move(lod));
}

void optimizeMesh(MeshData& mesh)
{
    if (mesh.vertices.empty() || mesh.indices.empty()) {
        return;
    }
    for (const SubMesh& submesh : mesh.submeshes) {
        optimizeRange(mesh, mesh.indices.data() + submesh.firstIndex, submesh.indexCount);
    }
    for (MeshLod& lod : mesh.lods) {
        for (const IndexRange& range : lod.submeshes) {
            optimizeRange(mesh, lod.indices.data() + range.firstIndex, range.indexCount);
        }
    }

    const std::vector<std::uint32_t> all = drawnIndices(mesh);
    std::vector<unsigned int> remap(mesh.vertices.size());
    const std::size_t
        used = meshopt_optimizeVertexFetchRemap(remap.data(), all.data(), all.size(), mesh.vertices.size());
    std::vector<Vertex> vertices(used);
    meshopt_remapVertexBuffer(
        vertices.data(),
        mesh.vertices.data(),
        mesh.vertices.size(),
        sizeof(Vertex),
        remap.data()
    );
    mesh.vertices = std::move(vertices);
    if (!mesh.skin.empty()) {
        std::vector<VertexSkin> skin(used);
        meshopt_remapVertexBuffer(skin.data(), mesh.skin.data(), mesh.skin.size(), sizeof(VertexSkin), remap.data());
        mesh.skin = std::move(skin);
    }
    meshopt_remapIndexBuffer(mesh.indices.data(), mesh.indices.data(), mesh.indices.size(), remap.data());
    for (MeshLod& lod : mesh.lods) {
        meshopt_remapIndexBuffer(lod.indices.data(), lod.indices.data(), lod.indices.size(), remap.data());
    }
    mesh.bounds = computeBounds(mesh.vertices);
}

} // namespace yqlora
