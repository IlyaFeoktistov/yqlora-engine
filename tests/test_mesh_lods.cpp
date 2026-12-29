#include "EngineRegistry.hpp"
#include "GltfBuilder.hpp"
#include "LoadFile.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/import/GltfLoader.hpp>
#include <yqlora/import/MeshOptimize.hpp>
#include <yqlora/import/ModelLods.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/material/MaterialData.hpp>
#include <yqlora/model/ModelData.hpp>
#include <yqlora/render/FrameData.hpp>
#include <yqlora/render/FrameExtract.hpp>
#include <yqlora/render/FrameMaterials.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/render/MeshLevels.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/render/Prepare.hpp>
#include <yqlora/render/RuntimeMeshes.hpp>
#include <yqlora/resource/ByteStream.hpp>
#include <yqlora/resource/CookedFormat.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <tuple>
#include <vector>

using namespace yqlora;
using namespace yqlora::test;
namespace fs = std::filesystem;
using Json = nlohmann::json;

namespace {

constexpr float kSphereRadius = 1.0f;
constexpr int kRings = 48;
constexpr int kSegments = 96;

// Сфера из колец: rings x segments четырёхугольников, нормали наружу. С
// split у верхней и нижней половины свои вершины и свой подмеш, на экваторе
// они совпадают точками.
MeshData sphere(bool split = false)
{
    MeshData mesh;
    const auto addHalf = [&](int fromRing, int toRing) {
        const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
        for (int ring = fromRing; ring <= toRing; ++ring) {
            const float theta = glm::pi<float>() * static_cast<float>(ring) / static_cast<float>(kRings);
            for (int segment = 0; segment <= kSegments; ++segment) {
                const float phi = glm::two_pi<float>() * static_cast<float>(segment) / static_cast<float>(kSegments);
                const Vec3 normal(std::sin(theta) * std::cos(phi), std::cos(theta), std::sin(theta) * std::sin(phi));
                mesh.vertices.push_back({.position = normal * kSphereRadius, .normal = normal});
            }
        }
        const auto first = static_cast<std::uint32_t>(mesh.indices.size());
        const auto row = static_cast<std::uint32_t>(kSegments + 1);
        for (int ring = 0; ring < toRing - fromRing; ++ring) {
            for (int segment = 0; segment < kSegments; ++segment) {
                const std::uint32_t a = base + static_cast<std::uint32_t>(ring) * row
                                        + static_cast<std::uint32_t>(segment);
                const std::uint32_t b = a + row;
                mesh.indices.insert(mesh.indices.end(), {a, a + 1, b, a + 1, b + 1, b});
            }
        }
        SubMesh submesh;
        submesh.firstIndex = first;
        submesh.indexCount = static_cast<std::uint32_t>(mesh.indices.size()) - first;
        mesh.submeshes.push_back(submesh);
    };
    if (split) {
        addHalf(0, kRings / 2);
        addHalf(kRings / 2, kRings);
    } else {
        addHalf(0, kRings);
    }
    mesh.bounds = computeBounds(mesh.vertices);

    return mesh;
}

std::size_t triangles(const std::vector<std::uint32_t>& indices)
{
    return indices.size() / MeshData::kTriangleCorners;
}

using Point = std::tuple<float, float, float>;
using Triangle = std::array<Point, 3>;

Point pointOf(const Vec3& position)
{
    return {position.x, position.y, position.z};
}

// Треугольники меша точками, каждый с наименьшей точки (обход тот же), без
// вырожденных: так сравниваются меши с другим порядком вершин и треугольников.
std::multiset<Triangle> triangleSet(const MeshData& mesh)
{
    std::multiset<Triangle> set;
    for (std::size_t i = 0; i < mesh.indices.size(); i += MeshData::kTriangleCorners) {
        Triangle triangle{
            pointOf(mesh.vertices[mesh.indices[i]].position),
            pointOf(mesh.vertices[mesh.indices[i + 1]].position),
            pointOf(mesh.vertices[mesh.indices[i + 2]].position),
        };
        std::ranges::rotate(triangle, std::ranges::min_element(triangle));
        set.insert(triangle);
    }

    return set;
}

// Точки, на которые ссылаются индексы диапазона.
std::set<Point> pointsOf(const MeshData& mesh, const std::vector<std::uint32_t>& indices, IndexRange range)
{
    std::set<Point> points;
    for (std::uint32_t i = 0; i < range.indexCount; ++i) {
        points.insert(pointOf(mesh.vertices[indices[range.firstIndex + i]].position));
    }

    return points;
}

// Меш с уровнями-заглушками: пороги половина, четверть и восьмая экрана.
MeshData steppedMesh()
{
    MeshData mesh = sphere();
    for (const float screenSize : {0.5f, 0.25f, 0.125f}) {
        mesh.lods.push_back(
            {.indices = mesh.indices,
             .submeshes = {{0, static_cast<std::uint32_t>(mesh.indices.size())}},
             .screenSize = screenSize}
        );
    }

    return mesh;
}

// Камера в точке z на оси +Z, смотрит в начало координат; угол обзора 60
// градусов по вертикали.
CameraData cameraAt(float z)
{
    constexpr float kFov = glm::pi<float>() / 3.0f;

    return {
        .view = glm::lookAt(Vec3(0.0f, 0.0f, z), Vec3(0.0f), Vec3(0.0f, 1.0f, 0.0f)),
        .projection = math::perspective(kFov, 1.0f, 0.1f, 1000.0f),
        .position = Vec3(0.0f, 0.0f, z),
    };
}

// Расстояние, на котором сфера вокруг границ mesh занимает долю share экрана камеры cameraAt.
float distanceFor(const MeshData& mesh, float share)
{
    const float radius = glm::length(mesh.bounds.max - mesh.bounds.min) * 0.5f;

    return radius * cameraAt(1.0f).projection[1][1] / share;
}

} // namespace

TEST_CASE("Mesh optimization: the same set of triangles in a new order, with the bones of each vertex")
{
    MeshData mesh = sphere(true);
    mesh.skin.resize(mesh.vertices.size());
    for (std::size_t v = 0; v < mesh.vertices.size(); ++v) {
        // Кость по высоте вершины: после перестановки она должна остаться при своей вершине.
        mesh.skin[v].joints.x = mesh.vertices[v].position.y > 0.0f ? 1.0f : 0.0f;
    }
    const std::multiset<Triangle> before = triangleSet(mesh);
    const std::vector<SubMesh> submeshes = mesh.submeshes;

    optimizeMesh(mesh);
    CHECK(triangleSet(mesh) == before);
    REQUIRE(mesh.skin.size() == mesh.vertices.size());
    for (std::size_t v = 0; v < mesh.vertices.size(); ++v) {
        CHECK(mesh.skin[v].joints.x == (mesh.vertices[v].position.y > 0.0f ? 1.0f : 0.0f));
    }
    // Подмеши не смешались: верхняя половина осталась в первом.
    REQUIRE(mesh.submeshes.size() == submeshes.size());
    for (std::size_t slot = 0; slot < submeshes.size(); ++slot) {
        CHECK(mesh.submeshes[slot].indexCount == submeshes[slot].indexCount);
    }
    for (std::uint32_t i = 0; i < mesh.submeshes[0].indexCount; ++i) {
        CHECK(mesh.vertices[mesh.indices[i]].position.y >= -1e-6f);
    }
}

TEST_CASE("Mesh levels: each keeps about its share of triangles, the thresholds go down")
{
    MeshData mesh = sphere();
    const std::size_t full = triangles(mesh.indices);
    generateLods(mesh, defaultLodSettings());
    REQUIRE(mesh.lods.size() == 3);
    float previous = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i < mesh.lods.size(); ++i) {
        const MeshLod& lod = mesh.lods[i];
        const float share = static_cast<float>(triangles(lod.indices)) / static_cast<float>(full);
        CAPTURE(i);
        CHECK(share == doctest::Approx(defaultLodSettings()[i].keep).epsilon(0.1));
        CHECK(lod.screenSize > 0.0f);
        CHECK(lod.screenSize < previous);
        previous = lod.screenSize;
        REQUIRE(lod.submeshes.size() == 1);
        CHECK(lod.submeshes[0].indexCount == lod.indices.size());
        for (const std::uint32_t index : lod.indices) {
            CHECK(index < mesh.vertices.size());
        }
    }

    // Свой порог уровня и уровень, что почти ничего не убавил бы (90 % из
    // 100 %), - на нём уровни и кончаются.
    MeshData custom = sphere();
    generateLods(custom, std::vector<LodSetting>{{.keep = 0.5f, .screenSize = 0.3f}, {.keep = 0.48f}});
    REQUIRE(custom.lods.size() == 1);
    CHECK(custom.lods[0].screenSize == 0.3f);
}

TEST_CASE("Mesh levels: the seam between two submeshes stays closed on every level")
{
    MeshData mesh = sphere(true);
    generateLods(mesh, defaultLodSettings());
    REQUIRE(!mesh.lods.empty());
    // Экватор: точки, общие для обоих подмешей основного уровня.
    const std::set<Point> top = pointsOf(
        mesh,
        mesh.indices,
        {mesh.submeshes[0].firstIndex, mesh.submeshes[0].indexCount}
    );
    const std::set<Point> bottom = pointsOf(
        mesh,
        mesh.indices,
        {mesh.submeshes[1].firstIndex, mesh.submeshes[1].indexCount}
    );
    std::vector<Point> seam;
    std::ranges::set_intersection(top, bottom, std::back_inserter(seam));
    // Первая и последняя точки кольца совпадают не до бита (синус 2 пи не ноль).
    REQUIRE(seam.size() >= static_cast<std::size_t>(kSegments));
    for (const MeshLod& lod : mesh.lods) {
        const std::set<Point> lodTop = pointsOf(mesh, lod.indices, lod.submeshes[0]);
        const std::set<Point> lodBottom = pointsOf(mesh, lod.indices, lod.submeshes[1]);
        for (const Point& point : seam) {
            CHECK(lodTop.contains(point));
            CHECK(lodBottom.contains(point));
        }
    }
}

TEST_CASE("Mesh levels: the lods import setting - default, none, own levels")
{
    CHECK(readLodSettings(Json::object()) == defaultLodSettings());
    CHECK(readLodSettings(Json{{kLodsSetting, Json::array()}}).empty());

    Json import = Json::object();
    const std::vector<LodSetting> own{{.keep = 0.4f}, {.keep = 0.1f, .screenSize = 0.05f}};
    writeLodSettings(import, own);
    CHECK(readLodSettings(import) == own);
    CHECK_FALSE(import[kLodsSetting][0].contains("screenSize"));
    writeLodSettings(import, defaultLodSettings());
    CHECK_FALSE(import.contains(kLodsSetting));
}

TEST_CASE("Mesh levels: nodes Name_LOD1 of a model file are the levels of the mesh of Name")
{
    GltfBuilder gltf;
    const int big = gltf.positions({0, 0, 0, 1, 0, 0, 0, 1, 0});
    const int small = gltf.positions({0, 0, 0, 0.5f, 0, 0, 0, 0.5f, 0});
    gltf.json["meshes"] = {
        {{"name", "Rock"}, {"primitives", {{{"attributes", {{"POSITION", big}}}}}}},
        {{"name", "RockLow"}, {"primitives", {{{"attributes", {{"POSITION", small}}}}}}},
    };
    gltf.json["nodes"] = {{{"name", "Rock"}, {"mesh", 0}}, {{"name", "Rock_LOD1"}, {"mesh", 1}}};
    gltf.json["scenes"] = {{{"nodes", {0, 1}}}};
    const fs::path file = freshDirectory("mesh_lods_file") / "rock.gltf";
    gltf.writeGltf(file);

    const LoadResult result = loadFile(GltfLoader{}, file, Json::object());
    REQUIRE(result.error.empty());
    const auto& model = *static_cast<const ModelData*>(result.resources[0].data.get());
    CHECK(model.roots == std::vector<std::size_t>{0});
    const auto found = std::ranges::find(result.resources, std::string("mesh:Rock"), &LoadedResource::key);
    REQUIRE(found != result.resources.end());
    const auto& rock = *static_cast<const MeshData*>(found->data.get());
    REQUIRE(rock.lods.size() == 1);
    CHECK(rock.lods[0].screenSize == 0.5f);
    CHECK(rock.vertices.size() == 6);
    REQUIRE(rock.lods[0].indices.size() == 3);
    for (const std::uint32_t index : rock.lods[0].indices) {
        CHECK(glm::length(rock.vertices[index].position) <= 0.5f);
    }
}

TEST_CASE("Mesh levels: the level follows the share of the screen and the bias, blending near a threshold")
{
    const MeshData mesh = steppedMesh();
    CHECK(chooseLevels(mesh, 1.0f, 0) == LevelChoice{.level = 0, .next = 0});
    CHECK(chooseLevels(mesh, 0.35f, 0) == LevelChoice{.level = 1, .next = 1});
    CHECK(chooseLevels(mesh, 0.18f, 0) == LevelChoice{.level = 2, .next = 2});
    CHECK(chooseLevels(mesh, 0.01f, 0) == LevelChoice{.level = 3, .next = 3});
    const LevelChoice middle = chooseLevels(mesh, 0.25f, 0);
    CHECK(middle.level == 1);
    CHECK(middle.next == 2);
    CHECK(middle.blend == doctest::Approx(0.5f));
    // Ближе к порогу сверху - больше от подробного уровня.
    CHECK(chooseLevels(mesh, 0.27f, 0).blend < 0.5f);

    CHECK(chooseLevels(mesh, 1.0f, 1).level == 1);
    CHECK(chooseLevels(mesh, 0.01f, -2).level == 1);
    CHECK(chooseLevels(mesh, 1.0f, kMaxLodBias).level == 3);
    // Сдвиг упёрся в край: растворять нечего.
    CHECK(chooseLevels(mesh, 0.125f, 1) == LevelChoice{.level = 3, .next = 3});

    // Сфера радиуса r на расстоянии d при угле 60 градусов: r * ctg(30) / d.
    const Bounds unit{Vec3(-1.0f), Vec3(1.0f)};
    const float radius = std::sqrt(3.0f);
    CHECK(screenShare(unit, cameraAt(10.0f)) == doctest::Approx(radius * std::sqrt(3.0f) / 10.0f));
    CHECK(screenShare(unit, cameraAt(1.0f)) >= 1.0f);
}

TEST_CASE("Mesh levels: a renderer draws the level of its distance, shadows draw one coarser")
{
    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    scene.createRoot<Node3D>("Root");
    MeshData data = sphere();
    generateLods(data, defaultLodSettings());
    REQUIRE(data.lods.size() == 3);
    const MeshData copy = data;
    auto& node = scene.root()->addChild<Node3D>("Ball");
    auto& renderer = node.addComponent<MeshRenderer>();
    renderer.setRuntimeMesh(addRuntimeMesh(services, std::move(data)), "Test");
    scene.updateTransforms();

    const auto draws = [&](float share, float scale = 1.0f) {
        FrameData frame;
        FrameMaterials materials(services.resources(), frame);
        const CameraData camera = cameraAt(distanceFor(copy, share));
        extractDrawItems(scene, materials, &camera, scale, frame);

        return frame.drawItems;
    };
    const auto rangeOf = [&](const DrawItem& item) {
        return IndexRange{item.firstIndex, item.indexCount};
    };

    // Вблизи: основной уровень в видах, первый - в тенях.
    const float nearShare = copy.lods[0].screenSize * 2.0f;
    std::vector<DrawItem> items = draws(nearShare);
    REQUIRE(items.size() == 2);
    CHECK(rangeOf(items[0]) == levelRange(copy, 0, 0));
    CHECK_FALSE(items[0].castShadows);
    CHECK_FALSE(items[0].shadowOnly);
    CHECK(rangeOf(items[1]) == levelRange(copy, 1, 0));
    CHECK(items[1].castShadows);
    CHECK(items[1].shadowOnly);
    // Вид не рисует элемент теней.
    FrameData frame;
    frame.drawItems = items;
    const MaterialData opaque{};
    frame.materials.push_back({.data = &opaque});
    for (DrawItem& item : frame.drawItems) {
        item.material = 0;
    }
    const ViewData view{.camera = cameraAt(distanceFor(copy, nearShare))};
    const PreparedView prepared = prepareView(frame.drawItems, frame.materials, view);
    REQUIRE(prepared.items.size() == 1);
    CHECK_FALSE(prepared.items[0]->shadowOnly);

    // Множитель дальности вдвое держит основной уровень вдвое дальше.
    const float pastFirst = copy.lods[0].screenSize * 0.8f;
    CHECK(rangeOf(draws(pastFirst, 2.0f)[0]) == levelRange(copy, 0, 0));
    CHECK(rangeOf(draws(pastFirst)[0]) != levelRange(copy, 0, 0));

    // На пороге второго уровня: первый и второй пополам в видах, второй и третий - в тенях.
    items = draws(copy.lods[1].screenSize);
    REQUIRE(items.size() == 4);
    CHECK(rangeOf(items[0]) == levelRange(copy, 1, 0));
    CHECK(items[0].lodFade == doctest::Approx(-0.5f));
    CHECK(rangeOf(items[1]) == levelRange(copy, 2, 0));
    CHECK(items[1].lodFade == doctest::Approx(0.5f));
    CHECK(items[2].shadowOnly);
    CHECK(rangeOf(items[2]) == levelRange(copy, 2, 0));
    CHECK(rangeOf(items[3]) == levelRange(copy, 3, 0));

    // Вдали тени и вид на последнем уровне: один элемент на оба.
    renderer.lodBias = kMaxLodBias;
    items = draws(nearShare);
    REQUIRE(items.size() == 1);
    CHECK(rangeOf(items[0]) == levelRange(copy, 3, 0));
    CHECK(items[0].castShadows);
    CHECK_FALSE(items[0].shadowOnly);
}

TEST_CASE("Mesh levels: levels go through the cooked form and back")
{
    MeshData mesh = sphere(true);
    generateLods(mesh, defaultLodSettings());
    CookedFormats formats;
    addEngineCookedFormats(formats);
    const CookedFormat* format = formats.find(MeshData::kResourceKind);
    REQUIRE(format);
    ByteWriter out;
    format->write(&mesh, out);
    ByteReader in(out.bytes());
    const std::shared_ptr<void> read = format->read(in);
    REQUIRE(read);
    const auto& back = *static_cast<const MeshData*>(read.get());
    REQUIRE(back.lods.size() == mesh.lods.size());
    for (std::size_t i = 0; i < mesh.lods.size(); ++i) {
        CHECK(back.lods[i].indices == mesh.lods[i].indices);
        CHECK(back.lods[i].submeshes == mesh.lods[i].submeshes);
        CHECK(back.lods[i].screenSize == mesh.lods[i].screenSize);
    }
    CHECK(drawnIndices(back).size() == drawnIndices(mesh).size());
}
