#include "EngineRegistry.hpp"
#include "GltfBuilder.hpp"
#include "ProjectPackage.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/import/ImportLoaders.hpp>
#include <yqlora/import/PackageWriter.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/material/MaterialData.hpp>
#include <yqlora/model/ModelData.hpp>
#include <yqlora/physics/PhysicsMaterialData.hpp>
#include <yqlora/physics/PhysicsMaterialFile.hpp>
#include <yqlora/project/GeneralSettings.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/render/TextureData.hpp>
#include <yqlora/resource/Package.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneBranches.hpp>
#include <yqlora/scene/SceneSerializer.hpp>

#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

using namespace yqlora;
using namespace yqlora::test;
namespace fs = std::filesystem;

namespace {

constexpr ResourceId kFirstId = 0x1000;
constexpr ResourceId kSecondId = 0x2000;
// Записи больше заголовка zstd: сжатие у них заметно.
constexpr std::size_t kEntrySize = 4096;

// Байты, которые zstd не сжимает.
std::vector<std::uint8_t> randomBytes(std::size_t size)
{
    std::mt19937 engine(1);
    std::vector<std::uint8_t> bytes(size);
    for (std::uint8_t& byte : bytes) {
        byte = static_cast<std::uint8_t>(engine());
    }

    return bytes;
}

PackageFile packageFile(ResourceId id, const std::string& path)
{
    PackageFile file;
    file.path = path;
    file.meta.id = id;
    file.meta.subresources = {{"mesh:Box", id + 1}};
    file.meta.import = R"({"compress":false})";

    return file;
}

// Пакет из двух записей: сжимаемой (нули) и несжимаемой.
fs::path writeTwoEntries(const fs::path& directory)
{
    const fs::path file = directory / "game.ypak";
    PackageWriter writer(file);
    REQUIRE(writer.add(packageFile(kFirstId, "models/box.glb"), std::vector<std::uint8_t>(kEntrySize, 0)));
    REQUIRE(writer.add(packageFile(kSecondId, "noise.bin"), randomBytes(kEntrySize)));
    REQUIRE(writer.finish("Game", {{"general", R"({"gameName":"Packed"})"}}));

    return file;
}

std::string damage(const fs::path& file, std::size_t offset)
{
    std::fstream stream(file, std::ios::binary | std::ios::in | std::ios::out);
    stream.seekp(static_cast<std::streamoff>(offset));
    stream.put('\x7F');
    stream.close();
    std::string error;
    CHECK_FALSE(Package::open(file, error));

    return error;
}

// Треугольник с материалом Paint и его текстурой Albedo внутри GLB.
void writeModel(const fs::path& file)
{
    GltfBuilder gltf;
    const int albedo = gltf.texture(tga(1, 1, {{200, 100, 50, 255}}), "Albedo");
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

} // namespace

TEST_CASE("Package: entries come back as written, compressed only when it helps")
{
    const fs::path directory = freshDirectory("package_entries");
    const fs::path file = writeTwoEntries(directory);
    CHECK_FALSE(fs::exists(fs::path(file).concat(".tmp")));

    std::string error;
    const auto package = Package::open(file, error);
    INFO(error);
    REQUIRE(package);
    CHECK(package->index().projectName == "Game");
    CHECK(package->index().settings.at("general") == R"({"gameName":"Packed"})");
    REQUIRE(package->index().files.size() == 2);

    const PackageFile* zeros = package->find(kFirstId);
    REQUIRE(zeros);
    CHECK(zeros->path == fs::path("models/box.glb"));
    CHECK(zeros->meta.subresources.at("mesh:Box") == kFirstId + 1);
    CHECK(zeros->meta.import == R"({"compress":false})");
    CHECK(zeros->packedSize < zeros->size);
    const auto zeroBytes = package->read(*zeros);
    REQUIRE(zeroBytes);
    CHECK(
        std::vector<std::uint8_t>(zeroBytes->bytes.begin(), zeroBytes->bytes.end())
        == std::vector<std::uint8_t>(kEntrySize, 0)
    );

    const PackageFile* noise = package->find(kSecondId);
    REQUIRE(noise);
    CHECK(noise->packedSize == noise->size);
    const auto noiseBytes = package->read(*noise);
    REQUIRE(noiseBytes);
    CHECK(std::vector<std::uint8_t>(noiseBytes->bytes.begin(), noiseBytes->bytes.end()) == randomBytes(kEntrySize));
    // Вложенный ресурс - не файл пакета.
    CHECK_FALSE(package->find(kFirstId + 1));

    PackageWriter twice(directory / "twice.ypak");
    CHECK(twice.add(packageFile(kFirstId, "a.bin"), randomBytes(1)));
    CHECK_FALSE(twice.add(packageFile(kFirstId, "b.bin"), randomBytes(1)));
    CHECK(twice.error().find("b.bin") != std::string::npos);
    CHECK_FALSE(twice.finish("Game", {}));
}

TEST_CASE("Package: a damaged or foreign file is not opened, a damaged entry is not read")
{
    const fs::path directory = freshDirectory("package_damaged");
    std::string error;
    CHECK_FALSE(Package::open(directory / "missing.ypak", error));
    CHECK_FALSE(error.empty());

    writeFile(directory / "text.ypak", "not a package at all, just some text");
    CHECK_FALSE(Package::open(directory / "text.ypak", error));
    CHECK(error == "not a game package");

    // Версия устройства пакета - сразу за меткой.
    CHECK(damage(writeTwoEntries(directory), sizeof(std::uint32_t)).find("another version") != std::string::npos);
    // Последний байт - конец сжатого оглавления.
    const fs::path indexDamaged = writeTwoEntries(directory);
    CHECK(damage(indexDamaged, fs::file_size(indexDamaged) - 1) == "the package index is damaged");

    const fs::path entryDamaged = writeTwoEntries(directory);
    std::size_t offset = 0;
    {
        const auto package = Package::open(entryDamaged, error);
        REQUIRE(package);
        offset = package->find(kFirstId)->offset + package->find(kFirstId)->packedSize / 2;
    }
    {
        std::fstream stream(entryDamaged, std::ios::binary | std::ios::in | std::ios::out);
        stream.seekp(static_cast<std::streamoff>(offset));
        stream.put('\x7F');
    }
    const auto package = Package::open(entryDamaged, error);
    REQUIRE(package);
    // Контрольная сумма zstd ловит порчу сжатой записи.
    CHECK_FALSE(package->read(*package->find(kFirstId)));
}

TEST_CASE("Package: a project loads from its package with no project folder present")
{
    const fs::path directory = freshDirectory("package_project/Game");
    const fs::path packageFile = freshDirectory("package_project/build") / "game.ypak";
    EngineRegistry registry;
    Input input;
    REQUIRE(Project::create(directory, "Game", registry));
    auto project = Project::open(directory, registry);
    REQUIRE(project);

    fs::create_directories(directory / "models");
    writeModel(directory / "models" / "box.glb");
    const ResourceId model = project->resources().add("models/box.glb");
    PhysicsMaterialData ice;
    ice.friction = 0.05f;
    REQUIRE(writePhysicsMaterialFile(directory / ("ice" + std::string(kPhysicsMaterialFileExtension)), ice));
    const ResourceId physics = project->resources().add("ice" + std::string(kPhysicsMaterialFileExtension));
    project->settings().get<GeneralSettings>().gameName = "Packed";

    ResourceId mesh = 0;
    ResourceId material = 0;
    ResourceId texture = 0;
    ResourceId level = 0;
    {
        EngineServices editor(input, registry);
        addImportLoaders(editor.resources());
        editor.resources().setMetaPolicy(MetaPolicy::Import);
        editor.setProject(&*project);
        {
            const SceneSerializer serializer(registry);
            Scene scene{editor};
            scene.createRoot<Node3D>("Level").addChild<Node3D>("Lamp");
            REQUIRE(serializer.save(scene, directory / "level.yscene"));
            level = project->resources().add("level.yscene");
        }
        REQUIRE(editor.resources().find<ModelData>(model));
        const auto& nested = project->resources().subresources(model);
        mesh = nested.at("mesh:Tri");
        material = nested.at("material:Paint");
        texture = nested.at("texture:Albedo");
        writeProjectPackage(editor.resources(), *project, packageFile);
        editor.setProject(nullptr);
    }
    project.reset();
    fs::remove_all(directory);

    auto packaged = Project::openPackage(packageFile, registry);
    REQUIRE(packaged);
    CHECK(packaged->package());
    CHECK(packaged->name() == "Game");
    CHECK(packaged->settings().get<GeneralSettings>().gameName == "Packed");
    CHECK(packaged->resources().path(texture) == fs::path("models/box.glb"));

    // Игра без библиотеки импорта: только загрузчики игры.
    EngineServices game(input, registry);
    game.setProject(&*packaged);
    ResourceCache& resources = game.resources();
    REQUIRE(resources.find<ModelData>(model));
    REQUIRE(resources.find<MeshData>(mesh));
    CHECK(resources.find<MeshData>(mesh)->vertices.size() == 3);
    const MaterialData* paint = resources.find<MaterialData>(material);
    REQUIRE(paint);
    // Ссылка материала на текстуру - ID из пакета, без .meta.
    CHECK(
        std::ranges::find_if(
            paint->textures,
            [&](const auto& entry) {
                return entry.second == texture;
            }
        )
        != paint->textures.end()
    );
    REQUIRE(resources.find<TextureData>(texture));
    // Материал физики лежит в пакете файлом и читается своим загрузчиком.
    const PhysicsMaterialData* friction = resources.find<PhysicsMaterialData>(physics);
    REQUIRE(friction);
    CHECK(friction->friction == doctest::Approx(0.05f));
    const SceneData* scene = resources.find<SceneData>(level);
    REQUIRE(scene);
    const auto root = SceneBranches::read(registry, scene->root, BranchIds::FromFile);
    REQUIRE(root);
    CHECK(root->name() == "Level");
    CHECK(root->children().size() == 1);
    // Ничего из пакета не пишется на диск.
    CHECK_FALSE(fs::exists(directory));
    game.setProject(nullptr);
}
