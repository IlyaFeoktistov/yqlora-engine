#include "EngineRegistry.hpp"
#include "GltfBuilder.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/import/ImportLoaders.hpp>
#include <yqlora/import/PackageBuild.hpp>
#include <yqlora/import/PackageEntry.hpp>
#include <yqlora/import/PackageWriter.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/material/MaterialData.hpp>
#include <yqlora/material/MaterialFile.hpp>
#include <yqlora/model/ModelData.hpp>
#include <yqlora/physics/PhysicsMaterialData.hpp>
#include <yqlora/physics/PhysicsMaterialFile.hpp>
#include <yqlora/project/BuildSettings.hpp>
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
#include <yqlora/ui/UiStyle.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <random>
#include <set>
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

// Пакет из всех файлов проекта, без обхода зависимостей: проверка чтения
// не зависит от того, что выбирает сборка.
void writeProjectPackage(ResourceCache& cache, const Project& project, const fs::path& file)
{
    PackageWriter writer(file);
    for (const auto& [id, path] : project.resources().paths()) {
        std::string error;
        auto entry = packageEntryOf(cache, project, id, error);
        INFO(error);
        REQUIRE(entry);
        REQUIRE(writer.add(std::move(entry->file), entry->bytes));
    }
    INFO(writer.error());
    REQUIRE(writer.finish(project.name(), project.settings().values()));
}

// Компонент игры со ссылками на ресурсы.
struct Holder final : Component {
    YQLORA_TYPE(Holder, Component)

    Ref<MaterialData> material;
    Ref<TextureAsset> texture;
};

// Проект для сборки: службы редактора с загрузчиками импорта.
struct BuildFixture {
    BuildFixture()
    {
        registry.registerComponent<Holder>()
            .property("material", &Holder::material)
            .property("texture", &Holder::texture);
        REQUIRE(Project::create(directory, "Game", registry));
        project = Project::open(directory, registry);
        REQUIRE(project);
        addImportLoaders(services.resources());
        services.resources().setMetaPolicy(MetaPolicy::Import);
        services.setProject(&*project);
    }

    ~BuildFixture()
    {
        services.setProject(nullptr);
    }

    ResourceId texture(const std::string& path)
    {
        const std::vector<std::uint8_t> bytes = tga(1, 1, {{10, 20, 30, 255}});
        writeFile(directory / path, std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));

        return project->resources().add(path);
    }

    ResourceId material(const std::string& path, ResourceId albedo)
    {
        MaterialData data;
        if (albedo != 0) {
            data.textures["albedo"] = albedo;
        }
        fs::create_directories((directory / path).parent_path());
        REQUIRE(writeMaterialFile(directory / path, data));

        return project->resources().add(path);
    }

    // Префаб или сцена: корень name с Holder, у которого ссылки material и texture.
    ResourceId tree(const std::string& path, ResourceId materialId, ResourceId textureId, ResourceId instanceOf = 0)
    {
        Scene scene{services};
        auto& root = scene.createRoot<Node3D>("Root");
        auto& holder = root.addComponent<Holder>();
        holder.material = {materialId};
        holder.texture = {textureId};
        if (instanceOf != 0) {
            Node* instance = scene.instantiate(Ref<Prefab>{instanceOf}, root);
            REQUIRE(instance);
            return save(scene, path, instance);
        }
        REQUIRE(serializer.save(scene, directory / path));

        return project->resources().add(path);
    }

    ResourceId save(Scene& scene, const std::string& path, Node* instance)
    {
        // Переопределение экземпляра: его ссылка видна только в развёрнутом дереве.
        instance->getComponent<Holder>()->material = {overrideMaterial};
        REQUIRE(serializer.save(scene, directory / path));

        return project->resources().add(path);
    }

    std::set<ResourceId> packedFiles(const fs::path& file) const
    {
        std::string error;
        const auto package = Package::open(file, error);
        REQUIRE(package);
        std::set<ResourceId> ids;
        for (const PackageFile& entry : package->index().files) {
            ids.insert(entry.meta.id);
        }

        return ids;
    }

    fs::path directory = freshDirectory("package_build/Game");
    fs::path output = freshDirectory("package_build/out") / "game.ypak";
    EngineRegistry registry;
    Input input;
    std::optional<Project> project;
    EngineServices services{input, registry};
    SceneSerializer serializer{registry};
    ResourceId overrideMaterial = 0;
};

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

TEST_CASE_FIXTURE(BuildFixture, "Package build: exactly the reachable resources, global nodes and Always include")
{
    const ResourceId used = texture("textures/used.tga");
    const ResourceId unused = texture("textures/unused.tga");
    const ResourceId globalTexture = texture("textures/global.tga");
    const ResourceId hint = texture("extra/hint.tga");
    const ResourceId paint = material("materials/paint.ymat", used);
    overrideMaterial = material("materials/override.ymat", 0);
    const ResourceId crate = tree("crate.yprefab", 0, 0);
    const ResourceId level = tree("level.yscene", paint, 0, crate);
    const ResourceId global = tree("global.yprefab", 0, globalTexture);
    auto& general = project->settings().get<GeneralSettings>();
    general.startupScene = {level};
    general.globalNodes = {Ref<Prefab>{global}};
    project->settings().get<BuildSettings>().alwaysInclude = {"extra"};

    const PackageContents contents = collectPackageFiles(services.resources(), *project, registry);
    const std::string firstError = contents.errors.empty() ? std::string() : contents.errors.front();
    INFO(firstError);
    CHECK(contents.errors.empty());
    const std::set<ResourceId> expected{level, paint, used, crate, overrideMaterial, global, globalTexture, hint};
    CHECK(std::set<ResourceId>(contents.files.begin(), contents.files.end()) == expected);
    CHECK(contents.files.size() == expected.size());
    CHECK(std::ranges::find(contents.files, unused) == contents.files.end());

    std::vector<std::string> errors;
    REQUIRE(buildPackage(services.resources(), *project, registry, output, errors));
    CHECK(packedFiles(output) == expected);
}

TEST_CASE_FIXTURE(BuildFixture, "Package build: a missing resource fails the build with its name and who uses it")
{
    std::vector<std::string> errors;
    CHECK_FALSE(buildPackage(services.resources(), *project, registry, output, errors));
    REQUIRE(errors.size() == 1);
    CHECK(errors.front().find("no startup scene") != std::string::npos);

    const ResourceId lost = texture("textures/lost.tga");
    const ResourceId paint = material("materials/paint.ymat", lost);
    constexpr ResourceId kNowhere = 0x0123456789ABCDEFull;
    const ResourceId level = tree("level.yscene", paint, kNowhere);
    project->settings().get<GeneralSettings>().startupScene = {level};
    project->settings().get<BuildSettings>().alwaysInclude = {"no/such/folder"};
    fs::remove(directory / "textures/lost.tga");

    CHECK_FALSE(buildPackage(services.resources(), *project, registry, output, errors));
    CHECK_FALSE(fs::exists(output));
    const auto mentions = [&](std::string_view first, std::string_view second) {
        return std::ranges::any_of(errors, [&](const std::string& error) {
            return error.find(first) != std::string::npos && error.find(second) != std::string::npos;
        });
    };
    CHECK(mentions("0123456789abcdef", "'level.yscene'"));
    CHECK(mentions("'textures/lost.tga'", "'materials/paint.ymat'"));
    CHECK(mentions("no/such/folder", "not a folder"));
    CHECK(errors.size() == 3);
}
