#include "EngineRegistry.hpp"
#include "GltfBuilder.hpp"
#include "TestFiles.hpp"
#include "TexturePixels.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/JsonFile.hpp>
#include <yqlora/import/ImportLoaders.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/material/MaterialData.hpp>
#include <yqlora/model/ModelData.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/render/TextureData.hpp>
#include <yqlora/resource/ByteStream.hpp>
#include <yqlora/resource/ImportCache.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneBranches.hpp>
#include <yqlora/scene/SceneSerializer.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <vector>

using namespace yqlora;
using namespace yqlora::test;
namespace fs = std::filesystem;

namespace {

// Треугольник с материалом Paint и его текстурой Albedo цвета red внутри GLB.
void writeModel(const fs::path& file, std::uint8_t red = 200)
{
    GltfBuilder gltf;
    const int albedo = gltf.texture(tga(1, 1, {{red, 100, 50, 255}}), "Albedo");
    gltf.json["materials"] = {
        {{"name", "Paint"}, {"pbrMetallicRoughness", {{"baseColorTexture", {{"index", albedo}}}}}}
    };
    const int positions = gltf.positions({0, 0, 0, 1, 0, 0, 0, 1, 0});
    gltf.json["meshes"] = {
        {{"name", "Tri"}, {"primitives", {{{"attributes", {{"POSITION", positions}}}, {"material", 0}}}}}
    };
    gltf.json["nodes"] = {{{"name", "Root"}, {"mesh", 0}}};
    gltf.writeGlb(file);
}

// Проект в своей папке и службы, которые читают его заново: каждый кэш
// ресурсов начинает пустым, как новый запуск редактора.
struct Fixture {
    Fixture()
    {
        REQUIRE(Project::create(directory, "Game", registry));
        project = Project::open(directory, registry);
        REQUIRE(project);
    }

    std::unique_ptr<EngineServices> start()
    {
        auto services = std::make_unique<EngineServices>(input, registry);
        addImportLoaders(services->resources());
        services->resources().setMetaPolicy(MetaPolicy::Import);
        services->setProject(&*project);

        return services;
    }

    // Файлы подготовленного в кэше импорта.
    std::vector<fs::path> cookedFiles() const
    {
        std::vector<fs::path> files;
        std::error_code ec;
        const fs::path cache = directory / Project::buildDirectoryName() / kImportCacheFolder;
        for (const auto& entry : fs::recursive_directory_iterator(cache, ec)) {
            if (entry.path().extension() == kCookedFileExtension) {
                files.push_back(entry.path());
            }
        }

        return files;
    }

    fs::path directory = freshDirectory("import_cache");
    EngineRegistry registry;
    std::optional<Project> project;
    Input input;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "Import cache: a second load of a model reads the cache, not glTF")
{
    writeModel(directory / "box.glb");
    const ResourceId file = project->resources().add("box.glb");

    ResourceId mesh = 0;
    ResourceId material = 0;
    ResourceId texture = 0;
    {
        auto services = start();
        REQUIRE(services->resources().find<ModelData>(file));
        CHECK(services->resources().importCache().cooked() == 1);
        CHECK(services->resources().importCache().hits() == 0);
        const auto& nested = project->resources().subresources(file);
        mesh = nested.at("mesh:Tri");
        material = nested.at("material:Paint");
        texture = nested.at("texture:Albedo");
        services->setProject(nullptr);
    }
    CHECK(cookedFiles().size() == 1);

    auto services = start();
    ResourceCache& resources = services->resources();
    const ModelData* model = resources.find<ModelData>(file);
    REQUIRE(model);
    CHECK(resources.importCache().cooked() == 0);
    CHECK(resources.importCache().hits() == 1);
    CHECK(model->nodes.at(0).name == "Root");
    REQUIRE(resources.find<MeshData>(mesh));
    CHECK(resources.find<MeshData>(mesh)->vertices.size() == 3);
    // Ссылка материала на текстуру - данные кэша, ID ставится заново.
    REQUIRE(resources.find<MaterialData>(material));
    CHECK(resources.find<MaterialData>(material)->textures.at("baseColorMap") == texture);
    const TextureData* albedo = resources.find<TextureData>(texture);
    REQUIRE(albedo);
    CHECK(nearPixels(firstPixels(*albedo), {200, 100, 50, 255}, kBc7Tolerance));
    services->setProject(nullptr);
}

TEST_CASE_FIXTURE(Fixture, "Import cache: a changed import setting or source cooks again, a damaged file too")
{
    writeModel(directory / "box.glb");
    const ResourceId file = project->resources().add("box.glb");
    auto services = start();
    ResourceCache& resources = services->resources();
    REQUIRE(resources.find<ModelData>(file));
    REQUIRE(resources.importCache().cooked() == 1);

    // Те же байты и настройки: из кэша.
    REQUIRE(resources.reload(file));
    CHECK(resources.importCache().hits() == 1);

    project->resources().setImportSettings(file, R"({"scale": 2.0})");
    REQUIRE(resources.reload(file));
    CHECK(resources.importCache().cooked() == 2);
    const ResourceId mesh = project->resources().subresources(file).at("mesh:Tri");
    CHECK(resources.find<MeshData>(mesh)->vertices.at(1).position.x == doctest::Approx(2.0f));

    // Испорченный файл кэша - промах, а не ошибка.
    for (const fs::path& cooked : cookedFiles()) {
        std::ofstream(cooked, std::ios::binary | std::ios::trunc) << "broken";
    }
    REQUIRE(resources.reload(file));
    CHECK(resources.importCache().cooked() == 3);
    CHECK(resources.find<MeshData>(mesh)->vertices.at(1).position.x == doctest::Approx(2.0f));
    services->setProject(nullptr);
}

TEST_CASE_FIXTURE(Fixture, "Import cache: the binary scene equals the JSON one after loading")
{
    {
        EngineServices services{input, registry};
        addImportLoaders(services.resources());
        Scene scene{services};
        auto& root = scene.createRoot<Node3D>("Level");
        root.transform().setPosition({1.0f, 2.0f, 3.0f});
        root.addChild<Node3D>("Lamp").setGroups({"lights"});
        REQUIRE(SceneSerializer(registry).save(scene, directory / "Level.yscene"));
    }
    const ResourceId level = project->resources().add("Level.yscene");
    const auto json = readJsonFile(directory / "Level.yscene");
    REQUIRE(json);
    const auto expected = SceneBranches::rootOfFile(*json);
    REQUIRE(expected);

    start()->resources().find<SceneData>(level);
    auto services = start();
    const SceneData* scene = services->resources().find<SceneData>(level);
    REQUIRE(scene);
    CHECK(services->resources().importCache().hits() == 1);
    CHECK(scene->root == *expected);
    services->setProject(nullptr);
}

TEST_CASE("ByteStream: reading past the end or a wrong length fails without reading outside")
{
    ByteWriter out;
    out.write(std::uint32_t{7});
    out.writeString("text");
    out.writeArray(std::span<const float>(std::vector<float>{1.0f, 2.0f}));
    out.writeJson({{"a", 1}});
    const std::vector<std::uint8_t> bytes = out.take();

    ByteReader in(bytes);
    CHECK(in.read<std::uint32_t>() == 7);
    CHECK(in.readString() == "text");
    CHECK(in.readArray<float>() == std::vector<float>{1.0f, 2.0f});
    CHECK(in.readJson() == nlohmann::json{{"a", 1}});
    CHECK(in.finished());
    CHECK(in.read<std::uint64_t>() == 0);
    CHECK(in.failed());

    // Длина больше остатка.
    ByteWriter lying;
    lying.writeSize(1000);
    lying.write(std::uint8_t{1});
    const std::vector<std::uint8_t> lie = lying.take();
    ByteReader truncated(lie);
    CHECK(truncated.readArray<std::uint32_t>().empty());
    CHECK(truncated.failed());
}

TEST_CASE_FIXTURE(
    Fixture,
    "Import cache: a project cooked with the importer is read without it, an uncooked file says why"
)
{
    writeModel(directory / "box.glb");
    const ResourceId model = project->resources().add("box.glb");
    {
        auto services = start();
        REQUIRE(services->resources().find<ModelData>(model));
        services->setProject(nullptr);
    }

    // Службы игры без библиотеки импорта: модели, картинки и шейдеры -
    // только подготовленные.
    EngineServices game{input, registry};
    game.setProject(&*project);
    ResourceCache& resources = game.resources();
    REQUIRE(resources.find<ModelData>(model));
    CHECK(resources.importCache().hits() == 1);
    CHECK(resources.importCache().cooked() == 0);
    const ResourceId mesh = project->resources().subresources(model).at("mesh:Tri");
    CHECK(resources.find<MeshData>(mesh));

    // Другое содержимое: ключ кэша - байты файла, а не его путь.
    writeModel(directory / "fresh.glb", 10);
    const ResourceId fresh = project->resources().add("fresh.glb");
    CHECK_FALSE(resources.find<ModelData>(fresh));
    REQUIRE(resources.status(fresh));
    CHECK(resources.status(fresh)->state == ResourceState::Error);
    CHECK(resources.status(fresh)->message.find("yqlora_import") != std::string::npos);
    game.setProject(nullptr);
}

TEST_CASE_FIXTURE(Fixture, "Import cache: files unused for a long time are removed, a read keeps a file")
{
    writeModel(directory / "box.glb");
    const ResourceId file = project->resources().add("box.glb");
    {
        auto services = start();
        REQUIRE(services->resources().find<ModelData>(file));
        services->setProject(nullptr);
    }
    const auto cooked = cookedFiles();
    REQUIRE(cooked.size() == 1);
    const fs::path cacheFolder = directory / Project::buildDirectoryName() / kImportCacheFolder;
    const auto old = fs::file_time_type::clock::now() - kCookedFileLifetime - std::chrono::days(1);
    const fs::path stale = cacheFolder / "zz" / ("stale" + std::string(kCookedFileExtension));
    writeFile(stale, "old");
    fs::last_write_time(stale, old);
    fs::last_write_time(cooked.front(), old);

    // Чтение из кэша обновляет время файла.
    {
        auto services = start();
        REQUIRE(services->resources().find<ModelData>(file));
        CHECK(services->resources().importCache().hits() == 1);
        services->setProject(nullptr);
    }
    CHECK(removeStaleCookedFiles(cacheFolder) == 1);
    CHECK_FALSE(fs::exists(stale));
    CHECK(fs::exists(cooked.front()));
}
