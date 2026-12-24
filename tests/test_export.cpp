#include "EngineRegistry.hpp"
#include "GltfBuilder.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/Utf8Path.hpp>
#include <yqlora/editor/ArchiveImport.hpp>
#include <yqlora/editor/ProjectArchive.hpp>
#include <yqlora/editor/ProjectManager.hpp>
#include <yqlora/import/ImportLoaders.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/material/MaterialData.hpp>
#include <yqlora/material/MaterialFile.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/ui/UiStyle.hpp>

#include <algorithm>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

using namespace yqlora;
using namespace yqlora::editor;
namespace fs = std::filesystem;

namespace {

// Компонент-скрипт игры: его исходник лежит в проекте.
struct Door final : Component {
    YQLORA_TYPE(Door, Component)

    Ref<MaterialData> material;
};

constexpr std::string_view kDoorHeader = "#pragma once\n#include \"shared/Math.hpp\"\nstruct Door {};\n";
constexpr std::string_view kDoorSource = "#include \"Door.hpp\"\n#include <yqlora/scripting/Script.hpp>\n";
constexpr std::string_view kMathHeader = "#pragma once\n";

// Проект со службами редактора: загрузчики импорта, .meta пишутся.
struct ProjectFixture {
    explicit ProjectFixture(const std::string& name)
        : directory(test::freshDirectory(fs::path("export") / name))
    {
        registry.registerComponent<Door>().sourceFile("scripts/Door.cpp").property("material", &Door::material);
        REQUIRE(Project::create(directory, "Game", registry));
        project = Project::open(directory, registry);
        REQUIRE(project);
        addImportLoaders(services.resources());
        services.resources().setMetaPolicy(MetaPolicy::Import);
        services.setProject(&*project);
    }

    ~ProjectFixture()
    {
        services.setProject(nullptr);
    }

    ResourceId texture(const std::string& path, std::uint8_t red)
    {
        const std::vector<std::uint8_t> bytes = test::tga(1, 1, {{red, 20, 30, 255}});
        test::writeFile(directory / path, std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));

        return project->resources().add(path);
    }

    ResourceId material(const std::string& path, ResourceId albedo)
    {
        MaterialData data;
        data.textures["albedo"] = albedo;
        fs::create_directories((directory / path).parent_path());
        REQUIRE(writeMaterialFile(directory / path, data));

        return project->resources().add(path);
    }

    // Сцена: корень с дверью, у двери материал.
    ResourceId scene(const std::string& path, ResourceId materialId)
    {
        Scene scene{services};
        scene.createRoot<Node3D>("Room").addComponent<Door>().material = {materialId};
        REQUIRE(serializer.save(scene, directory / path));

        return project->resources().add(path);
    }

    void reopen()
    {
        services.setProject(nullptr);
        project->scanResources();
        services.setProject(&*project);
    }

    fs::path directory;
    test::EngineRegistry registry;
    Input input;
    std::optional<Project> project;
    EngineServices services{input, registry};
    SceneSerializer serializer{registry};
};

// Сцена с материалом, текстурой и скриптом двери в проекте source.
struct Exported {
    ResourceId texture = 0;
    ResourceId material = 0;
    ResourceId scene = 0;
    fs::path archive;
};

Exported exportRoom(ProjectFixture& source)
{
    Exported exported;
    exported.texture = source.texture("textures/wood.tga", 200);
    source.texture("textures/unused.tga", 10);
    exported.material = source.material("materials/wood.ymat", exported.texture);
    exported.scene = source.scene("Room.yscene", exported.material);
    test::writeFile(source.directory / "scripts" / "Door.hpp", kDoorHeader);
    test::writeFile(source.directory / "scripts" / "Door.cpp", kDoorSource);
    test::writeFile(source.directory / "shared" / "Math.hpp", kMathHeader);
    test::writeFile(source.directory / "scripts" / "Other.cpp", "// not used\n");

    std::vector<std::string> errors;
    const auto manifest = resourceExport(
        source.services.resources(),
        *source.project,
        source.registry,
        exported.scene,
        errors
    );
    REQUIRE(manifest);
    exported.archive = source.directory.parent_path() / "Room.yexport";
    std::string error;
    REQUIRE(writeExport(exported.archive, source.directory, *manifest, error));

    return exported;
}

std::set<std::string> paths(const ExportManifest& manifest)
{
    std::set<std::string> result;
    for (const ExportedFile& file : manifest.files) {
        result.insert(toGenericUtf8(file.path));
    }

    return result;
}

} // namespace

TEST_CASE("Export: a scene archive holds exactly its dependencies and the scripts of its components")
{
    ProjectFixture source("scene_source");
    const Exported exported = exportRoom(source);

    std::string error;
    const auto archive = ExportArchive::open(exported.archive, error);
    INFO(error);
    REQUIRE(archive);
    CHECK(archive->manifest().kind == ExportKind::Resources);
    CHECK(
        paths(archive->manifest())
        == std::set<std::string>{
            "Room.yscene",
            "materials/wood.ymat",
            "textures/wood.tga",
            "scripts/Door.cpp",
            "scripts/Door.hpp",
            "shared/Math.hpp",
        }
    );
    const auto scene = std::ranges::find(archive->manifest().files, fs::path("Room.yscene"), &ExportedFile::path);
    REQUIRE(scene != archive->manifest().files.end());
    CHECK(scene->id == exported.scene);
    CHECK(archive->read("textures/wood.tga.meta"));
    CHECK(archive->read("scripts/Door.cpp") == std::string(kDoorSource));
    CHECK_FALSE(archive->read("scripts/Door.cpp.meta"));
}

TEST_CASE("Export: a scene imported into an empty project opens with the same references; again changes nothing")
{
    ProjectFixture source("import_source");
    const Exported exported = exportRoom(source);
    ProjectFixture target("import_target");
    std::string error;
    const auto archive = ExportArchive::open(exported.archive, error);
    REQUIRE(archive);

    const auto plan = planImport(*archive, *target.project, "imported", error);
    INFO(error);
    REQUIRE(plan);
    CHECK(plan->remap.empty());
    CHECK(std::ranges::none_of(plan->items, [](const ImportItem& item) {
        return item.skipped || item.newId || item.renamed;
    }));
    REQUIRE(applyImport(*archive, *plan, *target.project, error));
    target.reopen();
    CHECK(target.project->resources().id("imported/Room.yscene") == exported.scene);
    CHECK(target.project->resources().id("imported/textures/wood.tga") == exported.texture);
    CHECK(fs::exists(target.directory / "imported" / "scripts" / "Door.cpp"));
    const MaterialData* wood = target.services.resources().find<MaterialData>(exported.material);
    REQUIRE(wood);
    CHECK(wood->textures.at("albedo") == exported.texture);

    const auto again = planImport(*archive, *target.project, "imported", error);
    REQUIRE(again);
    CHECK(std::ranges::all_of(again->items, [](const ImportItem& item) {
        return item.skipped && !item.renamed && std::string_view(importStatusKey(item)) == "editor.import.skipped";
    }));
}

TEST_CASE("Export: an ID taken by another file is replaced and references to it are rewritten")
{
    ProjectFixture source("taken_source");
    const Exported exported = exportRoom(source);
    // Проект, куда тот же архив уже импортирован в другую папку: ID заняты.
    ProjectFixture target("taken_target");
    std::string error;
    const auto archive = ExportArchive::open(exported.archive, error);
    REQUIRE(archive);
    auto first = planImport(*archive, *target.project, "first", error);
    REQUIRE(first);
    REQUIRE(applyImport(*archive, *first, *target.project, error));
    target.reopen();

    const auto second = planImport(*archive, *target.project, "second", error);
    REQUIRE(second);
    CHECK(second->remap.contains(exported.texture));
    CHECK(second->remap.contains(exported.material));
    const auto textureItem = std::ranges::find(second->items, fs::path("textures/wood.tga"), &ImportItem::source);
    REQUIRE(textureItem != second->items.end());
    CHECK(textureItem->newId);
    CHECK(textureItem->id != exported.texture);
    // Строки окна импорта - из плана.
    CHECK(std::string_view(importStatusKey(*textureItem)) == "editor.import.newId");
    const auto doorItem = std::ranges::find(second->items, fs::path("scripts/Door.cpp"), &ImportItem::source);
    REQUIRE(doorItem != second->items.end());
    CHECK(std::string_view(importStatusKey(*doorItem)) == "editor.import.added");
    REQUIRE(applyImport(*archive, *second, *target.project, error));
    target.reopen();

    const ResourceId secondMaterial = target.project->resources().id("second/materials/wood.ymat");
    REQUIRE(secondMaterial != 0);
    CHECK(secondMaterial != exported.material);
    const MaterialData* wood = target.services.resources().find<MaterialData>(secondMaterial);
    REQUIRE(wood);
    // Материал второй копии ссылается на текстуру второй копии.
    CHECK(wood->textures.at("albedo") == target.project->resources().id("second/textures/wood.tga"));
    // Повторный импорт во вторую папку ничего не меняет.
    const auto third = planImport(*archive, *target.project, "second", error);
    REQUIRE(third);
    CHECK(std::ranges::all_of(third->items, [](const ImportItem& item) {
        return item.skipped;
    }));
}

TEST_CASE("Export: a different file at the same place gets a free name")
{
    ProjectFixture source("renamed_source");
    const Exported exported = exportRoom(source);
    ProjectFixture target("renamed_target");
    test::writeFile(target.directory / "scripts" / "Door.cpp", "// another door\n");
    std::string error;
    const auto archive = ExportArchive::open(exported.archive, error);
    REQUIRE(archive);
    const auto plan = planImport(*archive, *target.project, "", error);
    REQUIRE(plan);
    const auto door = std::ranges::find(plan->items, fs::path("scripts/Door.cpp"), &ImportItem::source);
    REQUIRE(door != plan->items.end());
    CHECK(door->renamed);
    CHECK(door->target == fs::path("scripts/Door 2.cpp"));
    CHECK(std::string_view(importStatusKey(*door)) == "editor.import.renamed");
}

TEST_CASE("Export: a project archive leaves out the cache and opens as a new project")
{
    ProjectFixture source("project_source");
    exportRoom(source);
    // Кэш импорта и сборка есть в папке проекта, в архив они не идут.
    REQUIRE(source.services.resources().find<MaterialData>(source.project->resources().id("materials/wood.ymat")));
    REQUIRE(fs::exists(source.directory / Project::buildDirectoryName()));
    const ExportManifest manifest = projectExport(*source.project);
    const auto files = paths(manifest);
    CHECK(files.contains(std::string(Project::fileName())));
    CHECK(files.contains("Room.yscene"));
    CHECK(files.contains("textures/unused.tga"));
    CHECK(std::ranges::none_of(files, [](const std::string& path) {
        return path.starts_with(".build") || path.ends_with(".meta");
    }));
    const fs::path archivePath = source.directory.parent_path() / "Project.yexport";
    std::string error;
    REQUIRE(writeExport(archivePath, source.directory, manifest, error));

    const auto archive = ExportArchive::open(archivePath, error);
    REQUIRE(archive);
    CHECK(archive->manifest().kind == ExportKind::Project);
    std::string refused;
    CHECK_FALSE(planImport(*archive, *source.project, "", refused));
    const fs::path copy = test::freshDirectory(fs::path("export") / "project_copy") / "Game";
    REQUIRE(extractProject(*archive, copy, error));
    const auto opened = Project::open(copy, source.registry);
    REQUIRE(opened);
    CHECK(opened->resources().id("Room.yscene") == source.project->resources().id("Room.yscene"));
    CHECK_FALSE(fs::exists(copy / Project::buildDirectoryName()));
    CHECK_FALSE(extractProject(*archive, copy, error));
}

TEST_CASE("Export: a file that is not an export archive is refused")
{
    const fs::path directory = test::freshDirectory(fs::path("export") / "broken");
    test::writeFile(directory / "text.yexport", "not a zip");
    std::string error;
    CHECK_FALSE(ExportArchive::open(directory / "text.yexport", error));
    CHECK_FALSE(error.empty());
}

TEST_CASE("Export: the list of projects unpacks a project archive into a new folder and lists it")
{
    ProjectFixture source("list_source");
    const Exported exported = exportRoom(source);
    const fs::path projectArchive = source.directory.parent_path() / "Game.yexport";
    std::string error;
    REQUIRE(writeExport(projectArchive, source.directory, projectExport(*source.project), error));

    const fs::path folder = test::freshDirectory(fs::path("export") / "list");
    ProjectManager manager(folder / "projects.json", source.serializer);
    const auto directory = manager.importArchive(projectArchive, folder / "unpacked", error);
    REQUIRE(directory);
    CHECK(*directory == folder / "unpacked" / "Game");
    CHECK(std::ranges::any_of(manager.rows(), [&](const ProjectManager::Row& row) {
        return row.directory == *directory;
    }));
    CHECK_FALSE(manager.importArchive(projectArchive, folder / "unpacked", error));
    CHECK(error == "projects.error.folderTaken");
    CHECK_FALSE(manager.importArchive(exported.archive, folder / "other", error));
    CHECK(error == "projects.error.notProjectArchive");
}
