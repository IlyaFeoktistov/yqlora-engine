#include "EngineRegistry.hpp"
#include "GltfBuilder.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/ImpostorBaking.hpp>
#include <yqlora/import/ImportLoaders.hpp>
#include <yqlora/import/ImpostorFile.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/material/MaterialData.hpp>
#include <yqlora/model/ModelData.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/FrameExtract.hpp>
#include <yqlora/render/FrameMaterials.hpp>
#include <yqlora/render/ImpostorData.hpp>
#include <yqlora/render/MeshLevels.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kTolerance = 1e-4f;

// Направления по сфере: шаг по углам, полюса и горизонт включены.
std::vector<Vec3> sphereDirections(bool hemisphere)
{
    std::vector<Vec3> directions;
    constexpr int kSteps = 12;
    for (int a = 0; a <= kSteps; ++a) {
        const float elevation = glm::pi<float>() * (static_cast<float>(a) / kSteps - 0.5f);
        if (hemisphere && elevation < 0.0f) {
            continue;
        }
        for (int b = 0; b < kSteps; ++b) {
            const float azimuth = glm::two_pi<float>() * static_cast<float>(b) / kSteps;
            directions.emplace_back(
                std::cos(elevation) * std::cos(azimuth),
                std::sin(elevation),
                std::cos(elevation) * std::sin(azimuth)
            );
        }
    }

    return directions;
}

TextureData atlas(int side, PixelFormat format, int bytesPerPixel)
{
    return {
        .width = side,
        .height = side,
        .format = format,
        .pixels = std::vector<std::uint8_t>(static_cast<std::size_t>(side * side * bytesPerPixel)),
    };
}

} // namespace

TEST_CASE("Impostors: octahedral directions round-trip over the hemisphere and the sphere")
{
    for (const bool hemisphere : {true, false}) {
        for (const Vec3& direction : sphereDirections(hemisphere)) {
            const Vec2 uv = impostorUv(direction, hemisphere);
            CHECK(uv.x >= -kTolerance);
            CHECK(uv.y <= 1.0f + kTolerance);
            const Vec3 back = impostorDirection(uv, hemisphere);
            CHECK(glm::length(back - direction) < 1e-3f);
        }
    }
    // Середина квадрата - взгляд сверху; у полусферы край - горизонт, у
    // сферы угол - взгляд снизу.
    CHECK(glm::length(impostorDirection(Vec2(0.5f), true) - Vec3(0.0f, 1.0f, 0.0f)) < kTolerance);
    CHECK(glm::length(impostorDirection(Vec2(0.5f), false) - Vec3(0.0f, 1.0f, 0.0f)) < kTolerance);
    CHECK(std::abs(impostorDirection(Vec2(1.0f, 0.3f), true).y) < kTolerance);
    CHECK(std::abs(impostorDirection(Vec2(0.0f, 0.0f), false).y + 1.0f) < kTolerance);
    // Взгляд снизу у полусферы прижимается к горизонту.
    CHECK(impostorDirection(impostorUv(Vec3(0.3f, -0.9f, 0.1f), true), true).y < kTolerance);
}

TEST_CASE("Impostors: a frame basis is orthonormal, up along +Y, and points at the viewer")
{
    for (const Vec3& direction : sphereDirections(false)) {
        const Mat3 basis = impostorFrameBasis(direction);
        CHECK(std::abs(glm::dot(basis[0], basis[1])) < kTolerance);
        CHECK(std::abs(glm::length(basis[0]) - 1.0f) < kTolerance);
        CHECK(glm::length(basis[2] - direction) < kTolerance);
        if (std::abs(direction.y) < 0.9f) {
            CHECK(basis[1].y > 0.0f);
        }
    }
    // Центр сферы - в середине кадра, сфера целиком внутри по глубине.
    const Vec3 center(1.0f, 2.0f, 3.0f);
    const Vec3 direction = glm::normalize(Vec3(1.0f, 0.5f, 0.0f));
    const Mat4 frame = impostorFrameProjection(2.0f) * impostorFrameView(center, 2.0f, direction);
    const Vec4 middle = frame * Vec4(center, 1.0f);
    CHECK(std::abs(middle.x) < kTolerance);
    CHECK(std::abs(middle.y) < kTolerance);
    const Vec4 near = frame * Vec4(center + direction * 2.0f, 1.0f);
    const Vec4 far = frame * Vec4(center - direction * 2.0f, 1.0f);
    CHECK(near.z >= -kTolerance);
    CHECK(far.z <= 1.0f + kTolerance);
    CHECK(near.z < far.z);
}

TEST_CASE("Impostors: dilation spreads covered pixels into empty ones inside each frame only")
{
    constexpr int kSide = 8;
    constexpr int kFrame = 4;
    constexpr int kBytes = 4;
    std::vector<std::uint8_t> color(kSide * kSide * kBytes, 0);
    // Один покрытый красный пиксель в кадре (0, 0) у его правого края.
    const auto at = [](int x, int y) {
        return static_cast<std::size_t>((y * kSide + x) * kBytes);
    };
    color[at(3, 1)] = 255;
    color[at(3, 1) + 3] = 255;
    const std::vector<std::uint8_t> coverage = color;
    dilateImpostorAtlas(color, coverage, kSide, kFrame, kBytes, kImpostorDilation, true);

    CHECK(color[at(0, 3)] == 255);
    CHECK(color[at(0, 3) + 3] == 0);
    // Соседний кадр не тронут.
    CHECK(color[at(4, 1)] == 0);
}

TEST_CASE("Impostors: the file of a model holds an impostor per mesh with its material and atlases, linked")
{
    constexpr int kFrames = 2;
    constexpr int kFrameSize = 16;
    constexpr int kSide = kFrames * kFrameSize;
    ImpostorBake bake;
    bake.data = {
        .frames = kFrames,
        .frameSize = kFrameSize,
        .hemisphere = false,
        .center = Vec3(0.0f, 1.0f, 0.0f),
        .radius = 2.0f,
    };
    bake.atlases[static_cast<std::size_t>(ImpostorChannel::Color)] = atlas(kSide, PixelFormat::Rgba8, 4);
    bake.atlases[static_cast<std::size_t>(ImpostorChannel::NormalDepth)] = atlas(kSide, PixelFormat::Rgba8, 4);
    bake.atlases[static_cast<std::size_t>(ImpostorChannel::Surface)] = atlas(kSide, PixelFormat::Rgba8, 4);
    const auto bytes = impostorFileBytes({{"mesh:Trunk", bake}, {"mesh:Leaves", bake}});
    REQUIRE(bytes);

    const ImpostorLoader loader;
    const LoadResult loaded = loader.load({
        .file = "tree.glb.yimpostor",
        .bytes = {reinterpret_cast<const char*>(bytes->data()), bytes->size()},
    });
    REQUIRE(loaded.error.empty());
    // Набор, и на каждый меш: три атласа (свечения нет), импостер и материал.
    REQUIRE(loaded.resources.size() == 1 + 2 * 5);
    const LoadedResource& set = loaded.resources.front();
    CHECK(set.key.empty());
    CHECK(set.kind == ImpostorSetData::kResourceKind);
    REQUIRE(set.links.size() == 2);
    CHECK(set.links[0].key == impostorKey("mesh:Trunk"));
    CHECK(set.links[0].field == "mesh:Trunk");

    const auto find = [&](const std::string& key) -> const LoadedResource* {
        for (const LoadedResource& resource : loaded.resources) {
            if (resource.key == key) {
                return &resource;
            }
        }

        return nullptr;
    };
    const LoadedResource* impostor = find(impostorKey("mesh:Leaves"));
    REQUIRE(impostor);
    CHECK(impostor->kind == ImpostorData::kResourceKind);
    const auto& data = *static_cast<const ImpostorData*>(impostor->data.get());
    CHECK(data.frames == kFrames);
    CHECK(data.frameSize == kFrameSize);
    CHECK_FALSE(data.hemisphere);
    CHECK(data.radius == 2.0f);
    REQUIRE(impostor->links.size() == 1);
    CHECK(impostor->links.front().key == impostorMaterialKey("mesh:Leaves"));

    const LoadedResource* material = find(impostorMaterialKey("mesh:Leaves"));
    REQUIRE(material);
    const auto& materialData = *static_cast<const MaterialData*>(material->data.get());
    CHECK(materialData.shader == builtin::kImpostorShader);
    CHECK(materialData.values.at(std::string(kImpostorFramesField)) == std::vector<float>{2.0f});
    CHECK(material->links.size() == 3);
    const LoadedResource* color = find(impostorAtlasKey("mesh:Leaves", "color"));
    REQUIRE(color);
    const auto& texture = *static_cast<const TextureData*>(color->data.get());
    CHECK(texture.width == kSide);
    CHECK(texture.mipLevels > 1);

    CHECK_FALSE(loader.load({.file = "broken.yimpostor", .bytes = "not an impostor"}).error.empty());
}

TEST_CASE("Impostors: the impostor is the level after the last level of the mesh, faded in at its threshold")
{
    MeshData mesh;
    mesh.lods = {{.screenSize = 0.5f}, {.screenSize = 0.2f}};
    const std::size_t impostor = impostorLevel(mesh);
    CHECK(impostor == 3);
    CHECK(chooseLevels(mesh, 0.3f, 0, 0.05f) == LevelChoice{.level = 1, .next = 1});
    CHECK(chooseLevels(mesh, 0.1f, 0, 0.05f) == LevelChoice{.level = 2, .next = 2});
    CHECK(chooseLevels(mesh, 0.01f, 0, 0.05f) == LevelChoice{.level = impostor, .next = impostor});
    const LevelChoice fading = chooseLevels(mesh, 0.05f, 0, 0.05f);
    CHECK(fading.level == 2);
    CHECK(fading.next == impostor);
    CHECK(fading.blend == doctest::Approx(0.5f));
    // Без импостера дальше последнего уровня меша не идёт; сдвиг доходит до импостера.
    CHECK(chooseLevels(mesh, 0.01f, 0).level == 2);
    CHECK(chooseLevels(mesh, 0.1f, 1, 0.05f).level == impostor);
    // Порог импостера выше последнего уровня меша прижимается к нему.
    CHECK(chooseLevels(mesh, 0.21f, 0, 0.9f).level == 1);
    // Меш без своих уровней: импостер - уровень 1.
    const MeshData plain;
    CHECK(chooseLevels(plain, 0.01f, 0, 0.05f) == LevelChoice{.level = 1, .next = 1});
}

TEST_CASE("Impostors: far away a renderer of a model mesh draws the impostor quad from the file next to the model")
{
    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    const auto directory = test::freshDirectory("impostor_extract");
    REQUIRE(Project::create(directory, "Game", registry));
    auto project = Project::open(directory, registry);
    REQUIRE(project);
    services.setProject(&*project);
    addImportLoaders(services.resources());
    services.resources().setMetaPolicy(MetaPolicy::Import);

    test::GltfBuilder gltf;
    const int positions = gltf.positions({-1, 0, 0, 1, 0, 0, 0, 2, 0});
    gltf.json["meshes"] = {{{"name", "Tree"}, {"primitives", {{{"attributes", {{"POSITION", positions}}}}}}}};
    gltf.json["nodes"] = {{{"name", "Tree"}, {"mesh", 0}}};
    gltf.writeGltf(directory / "tree.gltf");
    const ResourceId model = project->resources().add("tree.gltf");
    REQUIRE(services.resources().get<ModelData>(model));
    ResourceId mesh = 0;
    std::string meshKey;
    for (const auto& [key, id] : project->resources().subresources(model)) {
        if (key.starts_with("mesh:")) {
            mesh = id;
            meshKey = key;
        }
    }
    REQUIRE(mesh != 0);

    constexpr int kFrames = 2;
    constexpr int kFrameSize = 16;
    ImpostorBake bake;
    bake.data = {
        .frames = kFrames,
        .frameSize = kFrameSize,
        .center = Vec3(0.0f, 1.0f, 0.0f),
        .radius = 1.5f,
        .screenSize = 0.05f
    };
    for (const ImpostorChannel channel :
         {ImpostorChannel::Color, ImpostorChannel::NormalDepth, ImpostorChannel::Surface}) {
        bake.atlases[static_cast<std::size_t>(channel)] = atlas(kFrames * kFrameSize, PixelFormat::Rgba8, 4);
    }
    const auto bytes = impostorFileBytes({{meshKey, bake}});
    REQUIRE(bytes);
    std::ofstream(directory / "tree.gltf.yimpostor", std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes->data()), static_cast<std::streamsize>(bytes->size()));
    REQUIRE(project->resources().add("tree.gltf.yimpostor") != 0);

    Scene scene{services};
    auto& root = scene.createRoot<Node3D>("Root");
    root.addComponent<MeshRenderer>().setMesh(ResourceRef{mesh});
    scene.updateTransforms();
    const auto draws = [&](float distance) {
        FrameData frame;
        FrameMaterials materials(services.resources(), frame);
        const Vec3 eye(0.0f, 1.0f, distance);
        const CameraData camera{
            .view = glm::lookAt(eye, Vec3(0.0f, 1.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f)),
            .projection = math::perspective(glm::radians(60.0f), 1.0f, 0.1f, 1000.0f),
            .position = eye,
        };
        extractDrawItems(scene, materials, &camera, 1.0f, frame);
        // Элемент видов; тени могут рисовать уровень грубее своим.
        const auto view = std::ranges::find_if(frame.drawItems, [](const DrawItem& item) {
            return !item.shadowOnly;
        });
        REQUIRE(view != frame.drawItems.end());

        return std::pair(*view, frame.materials[view->material].shaderId);
    };
    const auto [near, nearShader] = draws(3.0f);
    CHECK(near.meshId == mesh);
    CHECK(nearShader == builtin::kStandardShader);
    const auto [far, farShader] = draws(300.0f);
    CHECK(far.meshId == builtin::kPlaneMesh);
    CHECK(farShader == builtin::kImpostorShader);
    CHECK(far.world == near.world);
}

TEST_CASE("Impostors: the import setting reads back what was written, out-of-range values pressed to the limits")
{
    nlohmann::json import = nlohmann::json::object();
    CHECK_FALSE(yqlora::editor::readImpostorSetting(import));
    const ImpostorSettings settings{.frames = 8, .frameSize = 64, .hemisphere = false, .screenSize = 0.1f};
    yqlora::editor::writeImpostorSetting(import, settings);
    CHECK(yqlora::editor::readImpostorSetting(import) == settings);

    import[yqlora::editor::kImpostorSetting]["frames"] = 1000;
    import[yqlora::editor::kImpostorSetting]["frameSize"] = 1;
    const auto pressed = yqlora::editor::readImpostorSetting(import);
    REQUIRE(pressed);
    CHECK(pressed->frames == kMaxImpostorFrames);
    CHECK(pressed->frameSize == kMinImpostorFrameSize);

    yqlora::editor::writeImpostorSetting(import, std::nullopt);
    CHECK_FALSE(import.contains(yqlora::editor::kImpostorSetting));
}
