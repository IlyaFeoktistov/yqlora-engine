#include "yqlora/splines/SplineMesh.hpp"

#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/render/RuntimeMeshes.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/splines/Spline.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

constexpr char kMeshOwner[] = "SplineMesh";
// Короче этого исходный меш вдоль -Z считается плоским: укладывать нечего.
constexpr float kMinMeshLength = 1e-4f;

Vec3 safeNormalize(const Vec3& v, const Vec3& fallback)
{
    const float length = glm::length(v);

    return length > 0.0f ? v / length : fallback;
}

} // namespace

MeshData bendAlongSpline(
    const MeshData& source,
    const Spline& spline,
    SplineMeshMode mode,
    int* copies,
    const Vec3& scale
)
{
    MeshData result;
    const float length = spline.length();
    const Vec3 size = glm::max(glm::abs(scale), Vec3(kMinMeshLength));
    const float meshLength = (source.bounds.max.z - source.bounds.min.z) * size.z;
    if (copies) {
        *copies = 0;
    }
    if (source.vertices.empty() || length <= 0.0f || meshLength < kMinMeshLength) {
        return result;
    }
    const int count = mode == SplineMeshMode::Repeat ? std::max(1, static_cast<int>(std::round(length / meshLength)))
                                                     : 1;
    const float piece = length / static_cast<float>(count);
    const float stretch = piece / meshLength;
    const auto* node = dynamic_cast<const Node3D*>(spline.owner());
    const Mat4 toLocal = node ? glm::inverse(node->worldMatrix()) : Mat4(1.0f);
    const Mat3 axesToLocal(toLocal);

    result.vertices.reserve(source.vertices.size() * static_cast<std::size_t>(count));
    for (int copy = 0; copy < count; ++copy) {
        for (const Vertex& vertex : source.vertices) {
            // Перед меша (его наибольшая z) - в начале копии: меш идёт вдоль -Z.
            const float distance = static_cast<float>(copy) * piece
                                   + (source.bounds.max.z - vertex.position.z) * size.z * stretch;
            const Pose frame = spline.frameAt(distance);
            const Vec3 right = frame.rotation * Vec3(1.0f, 0.0f, 0.0f);
            const Vec3 up = frame.rotation * Vec3(0.0f, 1.0f, 0.0f);
            const Vec3 back = frame.rotation * Vec3(0.0f, 0.0f, 1.0f);
            const Vec3 world = frame.position + right * (vertex.position.x * size.x)
                               + up * (vertex.position.y * size.y);
            // Растяжение осей (масштаб и укладка вдоль кривой) наклоняет
            // нормали обратно ему, а касательные - вместе с ним.
            const Vec3 along = size * Vec3(1.0f, 1.0f, stretch);
            const Vec3 normal = right * (vertex.normal.x / along.x) + up * (vertex.normal.y / along.y)
                                + back * (vertex.normal.z / along.z);
            const Vec3 tangent = right * (vertex.tangent.x * along.x) + up * (vertex.tangent.y * along.y)
                                 + back * (vertex.tangent.z * along.z);
            result.vertices.push_back({
                .position = Vec3(toLocal * Vec4(world, 1.0f)),
                .normal = safeNormalize(axesToLocal * normal, Vec3(0.0f, 1.0f, 0.0f)),
                .uv0 = vertex.uv0,
                .tangent = Vec4(safeNormalize(axesToLocal * tangent, Vec3(1.0f, 0.0f, 0.0f)), vertex.tangent.w),
            });
        }
    }
    // Подмеши остаются подмешами: в каждом - его треугольники всех копий.
    const auto perCopy = static_cast<std::uint32_t>(source.vertices.size());
    for (const SubMesh& submesh : source.submeshes) {
        SubMesh bent = submesh;
        bent.firstIndex = static_cast<std::uint32_t>(result.indices.size());
        for (int copy = 0; copy < count; ++copy) {
            const std::uint32_t base = perCopy * static_cast<std::uint32_t>(copy);
            for (std::uint32_t i = 0; i < submesh.indexCount; ++i) {
                result.indices.push_back(base + source.indices[submesh.firstIndex + i]);
            }
        }
        bent.indexCount = static_cast<std::uint32_t>(result.indices.size()) - bent.firstIndex;
        result.submeshes.push_back(std::move(bent));
    }
    result.bounds = computeBounds(result.vertices);
    if (copies) {
        *copies = count;
    }

    return result;
}

void SplineMesh::setSourceMesh(ResourceRef mesh)
{
    m_sourceMesh = mesh;
    rebuild();
}

void SplineMesh::setScale(const Vec3& scale)
{
    m_scale = scale;
    rebuild();
}

void SplineMesh::setMode(SplineMeshMode mode)
{
    m_mode = mode;
    rebuild();
}

void SplineMesh::onEnterScene()
{
    if (auto* spline = owner()->getComponent<Spline>()) {
        m_splineChanged = spline->onChanged.connect(*this, [this] {
            rebuild();
        });
    }
    rebuild();
}

void SplineMesh::onExitScene()
{
    m_splineChanged.disconnect();
    release();
}

void SplineMesh::rebuild()
{
    // Вне сцены меш не нужен: его построит вход в сцену.
    Scene* scene = owner() ? owner()->scene() : nullptr;
    auto* renderer = owner() ? owner()->getComponent<MeshRenderer>() : nullptr;
    const auto* spline = owner() ? owner()->getComponent<Spline>() : nullptr;
    if (!scene || !renderer || !spline) {
        return;
    }
    const LoadedData<MeshData> source = scene->services().resources().get<MeshData>(m_sourceMesh.id);
    MeshData data = source ? bendAlongSpline(*source.data, *spline, m_mode, &m_copies, m_scale) : MeshData{};
    if (data.vertices.empty()) {
        m_copies = 0;
        release();

        return;
    }
    if (m_mesh.id == 0 || !updateRuntimeMesh(scene->services(), m_mesh, data)) {
        m_mesh = addRuntimeMesh(scene->services(), std::move(data));
    }
    renderer->setRuntimeMesh(m_mesh, kMeshOwner);
}

void SplineMesh::release()
{
    const Scene* scene = owner() ? owner()->scene() : nullptr;
    if (m_mesh.id == 0 || !scene) {
        return;
    }
    if (auto* renderer = owner()->getComponent<MeshRenderer>(); renderer && renderer->runtimeMesh() == m_mesh) {
        renderer->setRuntimeMesh({}, {});
    }
    removeRuntimeMesh(scene->services(), m_mesh);
    m_mesh = {};
}

} // namespace yqlora
