#include "EngineRegistry.hpp"
#include "GltfBuilder.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/animation/Animation.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/JsonFile.hpp>
#include <yqlora/core/JsonId.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/MaterialPreview.hpp>
#include <yqlora/editor/ModelInspection.hpp>
#include <yqlora/editor/NoiseTextureEditing.hpp>
#include <yqlora/editor/Picking.hpp>
#include <yqlora/editor/ProjectFiles.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/editor/ResourceChoices.hpp>
#include <yqlora/editor/ResourceEditing.hpp>
#include <yqlora/editor/ResourceInspection.hpp>
#include <yqlora/editor/ResourceLabel.hpp>
#include <yqlora/editor/TextureInspection.hpp>
#include <yqlora/i18n/Translate.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/material/MaterialData.hpp>
#include <yqlora/material/MaterialFile.hpp>
#include <yqlora/math/Ray.hpp>
#include <yqlora/model/ModelData.hpp>
#include <yqlora/model/ModelPrefab.hpp>
#include <yqlora/noise/NoiseFile.hpp>
#include <yqlora/noise/NoiseTexture.hpp>
#include <yqlora/physics/PhysicsMaterialData.hpp>
#include <yqlora/physics/PhysicsMaterialFile.hpp>
#include <yqlora/project/GeneralSettings.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/BuiltinMeshes.hpp>
#include <yqlora/render/BuiltinTextures.hpp>
#include <yqlora/render/FrameData.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/render/TextureData.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/resource/ResourceKinds.hpp>
#include <yqlora/resource/ResourceLoader.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Prefab.hpp>
#include <yqlora/scene/PrefabExpansion.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneBranches.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scripting/GameModule.hpp>
#include <yqlora/shader/BuiltinShaders.hpp>
#include <yqlora/shader/ShaderData.hpp>
#include <yqlora/terrain/TerrainLayerFile.hpp>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

using namespace yqlora;
using namespace yqlora::editor;
using namespace yqlora::test;
namespace fs = std::filesystem;
using Json = nlohmann::json;

namespace {

// Дом: две двери с одним мешем и рама с другим, под общим узлом. Двери -
// материал Wood с текстурой Grain; у рамы первый подмеш без материала,
// второй - Glass.
GltfBuilder house()
{
    GltfBuilder gltf;
    const int positions = gltf.positions({0, 0, 0, 1, 0, 0, 0, 1, 0});
    const Json primitive{{"attributes", {{"POSITION", positions}}}};
    const int grain = gltf.texture(tga(1, 1, {{200, 150, 100, 255}}), "Grain");
    gltf.json["materials"] = {
        {{"name", "Wood"}, {"pbrMetallicRoughness", {{"baseColorTexture", {{"index", grain}}}}}},
        {{"name", "Glass"}, {"alphaMode", "BLEND"}},
    };
    Json wood = primitive;
    wood["material"] = 0;
    Json glass = primitive;
    glass["material"] = 1;
    gltf.json["meshes"] = {
        {{"name", "Door"}, {"primitives", {wood}}},
        {{"name", "Frame"}, {"primitives", {primitive, glass}}},
    };
    gltf.json["nodes"] = {
        {{"name", "House"}, {"children", {1, 2, 3}}, {"translation", {0.0, 1.0, 0.0}}},
        {{"name", "LeftDoor"}, {"mesh", 0}, {"translation", {-1.0, 0.0, 0.0}}},
        {{"name", "RightDoor"}, {"mesh", 0}, {"translation", {1.0, 0.0, 0.0}}},
        {{"mesh", 1}, {"scale", {2.0, 2.0, 2.0}}},
    };
    gltf.json["scenes"] = {{{"nodes", {0}}}};

    return gltf;
}

// Открытый в сессии проект с моделью models/house.glb.
struct Fixture {
    Fixture()
    {
        const auto location = test::freshDirectory("resource_editor");
        std::string error;
        const auto created = createProject(location, "Game", serializer, error);
        REQUIRE(created);
        directory = created->directory();
        fs::create_directories(directory / "models");
        house().writeGlb(directory / "models" / "house.glb");
        REQUIRE(session.open(*Project::open(directory, registry)));
        model = session.project()->resources().id("models/house.glb");
        REQUIRE(model != 0);
    }

    // Вложенный ресурс модели по ключу ("mesh:Door", "material:Wood").
    ResourceId mesh(const std::string& key)
    {
        REQUIRE(session.resources().find<ModelData>(model));

        return session.project()->resources().subresources(model).at(key);
    }

    // Экземпляр префаба или модели, как его ставит бросок.
    std::unique_ptr<Node> instance(ResourceId resource) const
    {
        return SceneBranches::instantiate(registry, resource, PrefabSources::of(services));
    }

    fs::path modelFile() const
    {
        return directory / "models" / "house.glb";
    }

    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
    fs::path directory;
    ResourceId model = 0;
};

const MeshRenderer* rendererOf(const Node& node)
{
    return node.getComponent<MeshRenderer>();
}

} // namespace

TEST_CASE_FIXTURE(Fixture, "A dropped model is an instance: its node tree under a node named after the file")
{
    const auto branch = instance(model);
    REQUIRE(branch);
    CHECK(branch->name() == "house");
    REQUIRE(branch->children().size() == 1);
    const auto& houseNode = static_cast<const Node3D&>(*branch->children()[0]);
    CHECK(houseNode.name() == "House");
    CHECK(houseNode.transform().position() == Vec3(0.0f, 1.0f, 0.0f));
    REQUIRE(houseNode.children().size() == 3);

    const Node& left = *houseNode.children()[0];
    const Node& right = *houseNode.children()[1];
    const auto& frame = static_cast<const Node3D&>(*houseNode.children()[2]);
    // Один меш у двух дверей - одна ссылка на один ресурс.
    REQUIRE(rendererOf(left));
    CHECK(rendererOf(left)->mesh().id == mesh("mesh:Door"));
    CHECK(rendererOf(right)->mesh().id == rendererOf(left)->mesh().id);
    CHECK(frame.name() == "Node3D");
    CHECK(frame.transform().scale() == Vec3(2.0f));
    CHECK(rendererOf(frame)->mesh().id == mesh("mesh:Frame"));
    CHECK(rendererOf(houseNode) == nullptr);

    // Меш - один узел с его именем.
    const auto single = instance(mesh("mesh:Frame"));
    REQUIRE(single);
    CHECK(single->name() == "Frame");
    CHECK(rendererOf(*single)->mesh().id == mesh("mesh:Frame"));

    // Сцена - не префаб и не модель.
    const ResourceId scene = session.project()->settings().get<GeneralSettings>().startupScene.id;
    REQUIRE(scene != 0);
    CHECK(instance(scene) == nullptr);
}

TEST_CASE_FIXTURE(Fixture, "A model as a prefab: IDs come from node names, the same after a re-export")
{
    const auto& resources = session.project()->resources();
    const auto first = modelBranch(model, session.resources(), &resources, registry);
    REQUIRE(first);
    const auto again = modelBranch(model, session.resources(), &resources, registry);
    REQUIRE(again);
    // Одно и то же дерево с одними и теми же ID при каждом построении.
    CHECK(*first == *again);
    const auto houseNode = (*first)["children"][0];
    const auto leftDoor = houseNode["children"][0];
    const auto rightDoor = houseNode["children"][1];
    CHECK(leftDoor["properties"]["name"] == "LeftDoor");
    CHECK(leftDoor["id"] != rightDoor["id"]);
    CHECK(leftDoor["components"][0]["id"] != rightDoor["components"][0]["id"]);

    // Перевыгрузка с теми же именами: те же ID; новое имя - новый ID.
    GltfBuilder gltf = house();
    gltf.json["nodes"][2]["name"] = "BackDoor";
    const fs::path file = modelFile();
    const auto time = fs::last_write_time(file);
    gltf.writeGlb(file);
    test::markRewritten(file, time);
    session.refreshResources();
    const auto exported = modelBranch(model, session.resources(), &resources, registry);
    REQUIRE(exported);
    const auto newHouse = (*exported)["children"][0];
    CHECK(newHouse["id"] == houseNode["id"]);
    CHECK(newHouse["children"][0]["id"] == leftDoor["id"]);
    CHECK(newHouse["children"][1]["id"] != rightDoor["id"]);

    // Брошенный экземпляр получает новый ID: два броска не совпадают.
    const auto one = instance(model);
    const auto two = instance(model);
    CHECK(one->id() != two->id());
    CHECK(one->children()[0]->id() != idFromJson(houseNode["id"]));
}

TEST_CASE_FIXTURE(Fixture, "Prefab files: created in Files, offered with models to a prefab field, scenes are not")
{
    ProjectFiles files(*session.project());
    const auto door = files.createPrefab("models", "Door", serializer);
    REQUIRE(door);
    CHECK(door->extension() == kPrefabFileExtension);
    const auto& resources = session.project()->resources();
    const ResourceId prefab = resources.id(*door);
    CHECK(session.resources().kindOf(*door) == Prefab::kResourceKind);

    const auto choices = resourceChoices(Prefab::kResourceKind, {}, &resources, session.resources());
    std::vector<ResourceId> ids;
    for (const ResourceChoice& choice : choices) {
        ids.push_back(choice.id);
    }
    CHECK(std::ranges::find(ids, prefab) != ids.end());
    CHECK(std::ranges::find(ids, model) != ids.end());
    const ResourceId scene = session.project()->settings().get<GeneralSettings>().startupScene.id;
    CHECK(std::ranges::find(ids, scene) == ids.end());
    CHECK(resourceForField(Prefab::kResourceKind, {}, model, &resources, session.resources()) == model);
    CHECK_FALSE(resourceForField(Prefab::kResourceKind, {}, scene, &resources, session.resources()));
}

TEST_CASE_FIXTURE(Fixture, "A model instance: slots of a model mesh get the materials of the file")
{
    const ResourceId wood = mesh("material:Wood");
    const ResourceId glass = mesh("material:Glass");
    const auto branch = instance(model);
    REQUIRE(branch);
    const Node& house = *branch->children()[0];
    const MeshRenderer* door = rendererOf(*house.children()[0]);
    REQUIRE(door);
    REQUIRE(door->materials().size() == 1);
    CHECK(door->materials()[0].id == wood);
    // Подмеш без материала - пустой слот, по нему рисуется материал по умолчанию.
    const MeshRenderer* frame = rendererOf(*house.children()[2]);
    REQUIRE(frame->materials().size() == 2);
    CHECK(frame->materials()[0].id == 0);
    CHECK(frame->materials()[1].id == glass);

    // Один меш модели - те же слоты.
    const auto single = instance(mesh("mesh:Frame"));
    REQUIRE(single);
    CHECK(rendererOf(*single)->materials() == frame->materials());
    // Встроенный меш не из модели: слотов нет.
    const auto cube = instance(builtin::kCubeMesh);
    REQUIRE(cube);
    CHECK(rendererOf(*cube)->materials().empty());
}

TEST_CASE_FIXTURE(Fixture, "A model material is read-only; its copy is a material file with the same values")
{
    const ResourceId wood = mesh("material:Wood");
    const auto written = fs::last_write_time(modelFile());
    ResourceEditing& editing = session.resourceEditing();
    REQUIRE(editing.find<MaterialData>(wood));
    const auto values = editing.find<MaterialData>(wood)->values;
    CHECK_FALSE(editing.editable(wood));
    CHECK_FALSE(editing.change<MaterialData>(wood, [](MaterialData& material) {
        material.values["roughness"] = {0.1f};
    }));
    CHECK_FALSE(editing.pending());
    CHECK(editing.find<MaterialData>(wood)->values == values);
    CHECK(fs::last_write_time(modelFile()) == written);

    // Копия рядом с моделью: имя предлагается по ключу материала.
    ProjectFiles files(*session.project());
    const NewResourceType& type = *findNewResourceType(MaterialData::kResourceKind);
    CHECK(files.suggestName(type, "models", "Wood") == "Wood");
    const std::uint64_t revision = session.project()->resources().filesRevision();
    const auto copy = files.createMaterial("models", "Wood", *editing.find<MaterialData>(wood));
    REQUIRE(copy);
    CHECK(session.project()->resources().filesRevision() > revision);
    CHECK(files.suggestName(type, "models", "Wood") == "Wood 2");
    const ResourceId copied = session.project()->resources().id(*copy);
    REQUIRE(editing.find<MaterialData>(copied));
    CHECK(editing.editable(copied));
    const MaterialData& original = *editing.find<MaterialData>(wood);
    const MaterialData& result = *editing.find<MaterialData>(copied);
    CHECK(result.shader == original.shader);
    CHECK(result.blend == original.blend);
    CHECK(result.cull == original.cull);
    CHECK(result.values == original.values);
    // Копия ссылается на вложенную текстуру модели.
    CHECK(result.textures == original.textures);
    CHECK(result.textures.at("baseColorMap") == mesh("texture:Grain"));
}

TEST_CASE_FIXTURE(Fixture, "A model texture is inspected read-only, with the sampling of the file")
{
    const auto grain = inspectTexture(session, mesh("texture:Grain"));
    REQUIRE(grain);
    CHECK_FALSE(grain->editable);
    CHECK(grain->import.sampling == grain->texture.data->sampling);
    CHECK(grain->import.sampling.colorSpace == ColorSpace::Srgb);
}

TEST_CASE_FIXTURE(Fixture, "SceneEditing: a model goes into the scene in one undo step, at the placement point")
{
    Node* root = session.scene().root();
    REQUIRE(root);
    const std::size_t before = root->children().size();
    // В новом проекте уже есть куб.
    const std::size_t meshes = session.scene().components<MeshRenderer>().size();
    Node* added = session.editing().addResource(model, nullptr, Vec3(3.0f, 0.0f, 4.0f));
    REQUIRE(added);
    CHECK(added->parent() == root);
    CHECK(static_cast<Node3D*>(added)->worldPosition() == Vec3(3.0f, 0.0f, 4.0f));
    CHECK(session.selection().selected() == added->id());
    CHECK(session.scene().components<MeshRenderer>().size() == meshes + 3);

    // Второй раз - уникальное имя среди соседей.
    Node* again = session.editing().addResource(model, nullptr);
    REQUIRE(again);
    CHECK(again->name() != added->name());

    REQUIRE(session.undo());
    REQUIRE(session.undo());
    CHECK(root->children().size() == before);
    CHECK(session.scene().components<MeshRenderer>().size() == meshes);
    REQUIRE(session.redo());
    CHECK(session.scene().components<MeshRenderer>().size() == meshes + 3);
}

TEST_CASE_FIXTURE(Fixture, "Scene with a model mesh is saved and reopened with the same references")
{
    Node* added = session.editing().addResource(mesh("mesh:Door"), nullptr);
    REQUIRE(added);
    REQUIRE(session.save());
    const fs::path scene = session.scenePath();
    session.close();

    REQUIRE(session.open(*Project::open(directory, registry)));
    REQUIRE(session.openScene(scene));
    const ResourceId door = mesh("mesh:Door");
    const auto renderers = session.scene().components<MeshRenderer>();
    CHECK(
        std::ranges::count_if(
            renderers,
            [&](const MeshRenderer* renderer) {
                return renderer->mesh().id == door;
            }
        )
        == 1
    );
    CHECK(session.resources().find<MeshData>(door));
}

TEST_CASE_FIXTURE(Fixture, "Re-export keeps references; a deleted file leaves them missing, and they come back")
{
    const ResourceId door = mesh("mesh:Door");
    const Node* added = session.editing().addResource(door, nullptr);
    REQUIRE(added);
    const NodeId doorId = added->id();

    // Перевыгрузка: другой порядок мешей, тот же Door.
    GltfBuilder gltf = house();
    std::swap(gltf.json["meshes"][0], gltf.json["meshes"][1]);
    const fs::path file = directory / "models" / "house.glb";
    const auto time = fs::last_write_time(file);
    gltf.writeGlb(file);
    test::markRewritten(file, time);
    session.refreshResources();
    CHECK(mesh("mesh:Door") == door);
    CHECK(session.resources().find<MeshData>(door));

    // Файл удалили мимо редактора: ссылка в сцене остаётся, меша нет.
    fs::remove(file);
    session.refreshResources();
    CHECK(session.resources().find<MeshData>(door) == nullptr);
    // Экземпляр, чей префаб пропал, остаётся, каким был.
    const Node* doorNode = session.findNode(doorId);
    REQUIRE(doorNode);
    CHECK(rendererOf(*doorNode)->mesh().id == door);
    CHECK(resourceLabel(ResourceRef{door}, &session.project()->resources()) == tr("editor.inspector.missing"));

    // Вернули вместе с .meta - всё на месте.
    gltf.writeGlb(file);
    session.refreshResources();
    CHECK(session.resources().find<MeshData>(door));
}

TEST_CASE_FIXTURE(Fixture, "Resource inspection: meshes of a model, import settings applied with a new revision")
{
    const auto inspected = inspectResource(session, model);
    REQUIRE(inspected);
    CHECK(inspected->kind == ModelData::kResourceKind);
    REQUIRE(inspected->status);
    CHECK(inspected->status->state == ResourceState::Ready);
    // Вложенный ресурс показан под файлом модели, со своим видом и ключом.
    const auto nested = inspectResource(session, mesh("mesh:Door"));
    REQUIRE(nested);
    CHECK(nested->path == "models/house.glb");
    CHECK(nested->nestedKey == "Door");
    CHECK(nested->kind == MeshData::kResourceKind);
    CHECK(inspected->nestedKey.empty());
    CHECK(isResourceFile(session, model));
    CHECK_FALSE(isResourceFile(session, mesh("mesh:Door")));
    CHECK_FALSE(isResourceFile(session, builtin::kDefaultMaterial));
    // Встроенный ресурс тоже показывается: под своим именем, без файла, только для чтения.
    const auto sky = inspectResource(session, builtin::kDefaultSkyMaterial);
    REQUIRE(sky);
    CHECK(sky->name == "Default Sky");
    CHECK(sky->path.empty());
    CHECK(sky->kind == MaterialData::kResourceKind);
    CHECK_FALSE(session.resourceEditing().editable(builtin::kDefaultSkyMaterial));
    CHECK(inspected->name == "house.glb");
    CHECK(nested->name == "Door");
    const auto scene = inspectResource(session, session.project()->settings().get<GeneralSettings>().startupScene.id);
    REQUIRE(scene);
    CHECK(scene->kind == kinds::kScene);
    // Сцену кэш читает в SceneData, как любой ресурс.
    REQUIRE(scene->status);
    CHECK(scene->status->state == ResourceState::Ready);

    const auto house = inspectModel(session, model);
    REQUIRE(house);
    CHECK(house->nodes == 4);
    REQUIRE(house->meshes.size() == 2);
    CHECK(house->meshes[0].label == "Door");
    CHECK(house->meshes[0].vertices == 3);
    CHECK(house->meshes[0].triangles == 1);
    CHECK(house->import == ModelImport{});
    CHECK_FALSE(inspectModel(session, mesh("mesh:Door")));
    CHECK_FALSE(inspectTexture(session, model));

    const ResourceId door = mesh("mesh:Door");
    const std::uint64_t revision = session.resources().status(door)->revision;
    REQUIRE(applyModelImport(session, model, ModelImport{0.5f}));
    CHECK(session.resources().status(door)->revision > revision);
    CHECK(session.resources().find<MeshData>(door)->vertices[1].position.x == doctest::Approx(0.5f));
    CHECK(inspectModel(session, model)->import == ModelImport{0.5f});
    CHECK(house->meshes[0].levelTriangles.empty());
    // Без уровней детализации - пустой список в .meta.
    ModelImport noLevels;
    noLevels.lods.clear();
    REQUIRE(applyModelImport(session, model, noLevels));
    CHECK(inspectModel(session, model)->import.lods.empty());
    CHECK(session.project()->resources().importSettings(model) == R"({"lods":[]})");
    // Масштаб 1 и уровни по умолчанию - в .meta их нет.
    REQUIRE(applyModelImport(session, model, ModelImport{}));
    CHECK(session.project()->resources().importSettings(model) == "{}");
}

TEST_CASE("Model inspection: animations of a model and their loops, kept in the import settings")
{
    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    std::string error;
    const auto created = createProject(test::freshDirectory("model_animations"), "Game", serializer, error);
    REQUIRE_MESSAGE(created, error);
    test::animatedColumn().writeGltf(created->directory() / "column.gltf");
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
    REQUIRE(session.open(*Project::open(created->directory(), registry)));
    const ResourceId model = session.project()->resources().id("column.gltf");

    const auto column = inspectModel(session, model);
    REQUIRE(column);
    REQUIRE(column->animations.size() == 1);
    CHECK(column->animations[0].name == "Bend");
    CHECK(column->animations[0].length == doctest::Approx(1.0f));
    CHECK(column->animations[0].tracks == 2);
    REQUIRE(column->import.animationLoops.size() == 1);
    CHECK(column->import.animationLoops[0].loop == AnimationLoop::Loop);

    ModelImport once = column->import;
    once.animationLoops[0].loop = AnimationLoop::None;
    REQUIRE(applyModelImport(session, model, once));
    CHECK(inspectModel(session, model)->import == once);
    CHECK(session.resources().find<AnimationData>(column->animations[0].id)->loop == AnimationLoop::None);
    // Loop - по умолчанию, в .meta его нет.
    REQUIRE(applyModelImport(session, model, column->import));
    CHECK(session.project()->resources().importSettings(model) == "{}");
}

TEST_CASE("Selection: keepNodes drops the nodes that are gone and keeps the order")
{
    Selection selection;
    selection.select(3);
    selection.toggle(5);
    selection.toggle(7);
    selection.keepNodes([](NodeId id) {
        return id != 5;
    });
    CHECK(std::vector<NodeId>(selection.nodes().begin(), selection.nodes().end()) == std::vector<NodeId>{3, 7});
    CHECK(selection.selected() == 7);
}

TEST_CASE("Selection: a resource and nodes are not selected together")
{
    Selection selection;
    selection.select(5);
    selection.selectResource(42);
    CHECK(selection.resource() == 42);
    CHECK(selection.empty());
    selection.select(7);
    CHECK(selection.resource() == 0);
    selection.selectResource(42);
    selection.toggle(8);
    CHECK(selection.resource() == 0);
    CHECK(selection.selected() == 8);
}

TEST_CASE("Labels of nested resources and placement in the viewport")
{
    CHECK(subresourceName("mesh:Door#1") == "Door");
    CHECK(subresourceName("mesh:Door#1#1") == "Door#1");
    CHECK(subresourceName("mesh:#2").empty());
    CHECK(subresourceLocalKey("mesh:Door#1") == "Door#1");
    CHECK(subresourceLocalKey("mesh:#2") == "#2");

    // Сверху на землю - точка на земле; вдоль земли - на фиксированном расстоянии.
    CHECK(placementPoint({Vec3(1.0f, 5.0f, 0.0f), Vec3(0.0f, -2.0f, 0.0f)}) == Vec3(1.0f, 0.0f, 0.0f));
    const Vec3 ahead = placementPoint({Vec3(0.0f, 1.0f, 0.0f), Vec3(0.0f, 0.0f, -1.0f)});
    CHECK(ahead == Vec3(0.0f, 1.0f, -kPlacementDistance));
    const Vec3 far = placementPoint({Vec3(0.0f, 1000.0f, 0.0f), Vec3(0.0f, -1.0f, 0.0f)});
    CHECK(far.y == doctest::Approx(1000.0f - kPlacementDistance));
}

TEST_CASE_FIXTURE(Fixture, "resourceChoices: built-in resources first, then nested ones by file; files of a kind")
{
    const auto& resources = session.project()->resources();
    const auto meshes = resourceChoices(MeshData::kResourceKind, {}, &resources, session.resources());
    REQUIRE(meshes.size() == builtinMeshes().size() + 2);
    CHECK(meshes[0].builtin);
    CHECK(meshes[0].label == "cube");
    const ResourceChoice& door = meshes[builtinMeshes().size()];
    CHECK_FALSE(door.builtin);
    CHECK(door.label == "Door");
    CHECK(door.group == "models/house.glb");
    CHECK(door.id == mesh("mesh:Door"));

    // Сцены - файлы верхнего уровня, без групп; текстура в проекте одна, в
    // модели, после встроенных сеток.
    const auto scenes = resourceChoices(kinds::kScene, {}, &resources, session.resources());
    REQUIRE(scenes.size() == 1);
    CHECK(scenes[0].group.empty());
    const auto textures = resourceChoices(TextureData::kResourceKind, {}, &resources, session.resources());
    REQUIRE(textures.size() == builtinTextures().size() + 1);
    CHECK(textures[0].label == "Grid 1m");
    CHECK(textures.back().id == mesh("texture:Grain"));
    // Встроенные ресурсы любого вида - из одной таблицы.
    const auto shaders = resourceChoices(ShaderData::kResourceKind, {}, nullptr, session.resources());
    REQUIRE(shaders.size() == builtinShaders().size());
    CHECK(shaders[0].label == "Standard");
    // Без проекта - только встроенные.
    CHECK(resourceChoices(MeshData::kResourceKind, {}, nullptr, session.resources()).size() == builtinMeshes().size());
}

TEST_CASE_FIXTURE(Fixture, "resourceForField: a model on a mesh field gives its first mesh, a wrong kind is refused")
{
    const auto& resources = session.project()->resources();
    ResourceCache& cache = session.resources();
    CHECK(resourceForField(MeshData::kResourceKind, {}, model, &resources, cache) == mesh("mesh:Door"));
    CHECK(resourceForField(MeshData::kResourceKind, {}, mesh("mesh:Frame"), &resources, cache) == mesh("mesh:Frame"));
    CHECK(resourceForField(MeshData::kResourceKind, {}, builtin::kCubeMesh, &resources, cache) == builtin::kCubeMesh);
    const ResourceId scene = session.project()->settings().get<GeneralSettings>().startupScene.id;
    CHECK(resourceForField(kinds::kScene, {}, scene, &resources, cache) == scene);
    CHECK_FALSE(resourceForField(MeshData::kResourceKind, {}, scene, &resources, cache));
    CHECK(resourceForField(TextureData::kResourceKind, {}, model, &resources, cache) == mesh("texture:Grain"));
    CHECK_FALSE(resourceForField(TextureData::kResourceKind, {}, mesh("mesh:Door"), &resources, cache));
    CHECK_FALSE(resourceForField(TextureData::kResourceKind, {}, builtin::kCubeMesh, &resources, cache));
}

TEST_CASE_FIXTURE(
    Fixture,
    "The sky field offers only sky materials, a mesh slot only surface ones, a decal and a terrain only their own"
)
{
    ResourceCache& cache = session.resources();
    ProjectFiles files(*session.project());
    const NewResourceContext context{serializer, YQLORA_ASSETS_DIR};
    const auto skyShader = findNewResourceType(editor::kSkyShaderKind)->create(files, {}, "Clouds", context);
    REQUIRE(skyShader);
    REQUIRE(writeMaterialFile(
        session.project()->directory() / "Clouds.ymat",
        {.shader = session.project()->resources().id(*skyShader)}
    ));
    const ResourceId clouds = session.project()->resources().add("Clouds.ymat");
    REQUIRE(writeMaterialFile(session.project()->directory() / "Wood.ymat", MaterialData{}));
    const ResourceId wood = session.project()->resources().add("Wood.ymat");
    const ResourceDatabase& resources = session.project()->resources();

    const auto ids = [&](std::string_view use) {
        std::vector<ResourceId> result;
        for (const ResourceChoice& choice : resourceChoices(MaterialData::kResourceKind, use, &resources, cache)) {
            result.push_back(choice.id);
        }

        return result;
    };
    const auto sky = ids(uses::kSkyMaterial);
    CHECK(std::ranges::find(sky, builtin::kDefaultSkyMaterial) != sky.end());
    CHECK(std::ranges::find(sky, clouds) != sky.end());
    CHECK(std::ranges::find(sky, builtin::kDefaultMaterial) == sky.end());
    CHECK(std::ranges::find(sky, wood) == sky.end());
    const auto surface = ids(uses::kSurfaceMaterial);
    CHECK(std::ranges::find(surface, wood) != surface.end());
    CHECK(std::ranges::find(surface, clouds) == surface.end());
    const auto particle = ids(uses::kParticleMaterial);
    CHECK(std::ranges::find(particle, builtin::kDefaultParticleMaterial) != particle.end());
    CHECK(std::ranges::find(particle, wood) == particle.end());
    CHECK(std::ranges::find(surface, builtin::kAdditiveParticleMaterial) == surface.end());
    // Новый материал декали - копия декали по умолчанию, на шейдере Decal.
    const auto stain = findNewResourceType(editor::kDecalMaterialKind)->create(files, {}, "Stain", context);
    REQUIRE(stain);
    const ResourceId stainId = resources.id(*stain);
    REQUIRE(cache.find<MaterialData>(stainId));
    CHECK(cache.find<MaterialData>(stainId)->shader == builtin::kDecalShader);
    CHECK(
        cache.find<MaterialData>(stainId)->values == cache.find<MaterialData>(builtin::kDefaultDecalMaterial)->values
    );
    const auto decal = ids(uses::kDecalMaterial);
    CHECK(std::ranges::find(decal, builtin::kDefaultDecalMaterial) != decal.end());
    CHECK(std::ranges::find(decal, stainId) != decal.end());
    CHECK(std::ranges::find(decal, wood) == decal.end());
    CHECK(std::ranges::find(surface, builtin::kDefaultDecalMaterial) == surface.end());
    // Материал ландшафта - тоже свой: только в поле ландшафта.
    const auto terrain = ids(uses::kTerrainMaterial);
    CHECK(std::ranges::find(terrain, builtin::kDefaultTerrainMaterial) != terrain.end());
    CHECK(std::ranges::find(terrain, wood) == terrain.end());
    CHECK(std::ranges::find(surface, builtin::kDefaultTerrainMaterial) == surface.end());
    CHECK(ids({}).size() == sky.size() + surface.size() + particle.size() + decal.size() + terrain.size());

    CHECK(resourceForField(MaterialData::kResourceKind, uses::kSkyMaterial, clouds, &resources, cache) == clouds);
    CHECK_FALSE(resourceForField(MaterialData::kResourceKind, uses::kSkyMaterial, wood, &resources, cache));
}

TEST_CASE_FIXTURE(Fixture, "resourceChoices: nested resources follow the file order, a removed one is not offered")
{
    const ResourceId frame = mesh("mesh:Frame");
    GltfBuilder gltf = house();
    gltf.json["meshes"] = {gltf.json["meshes"][1]};
    gltf.json["nodes"][1].erase("mesh");
    gltf.json["nodes"][2].erase("mesh");
    gltf.json["nodes"][3]["mesh"] = 0;
    const fs::path file = directory / "models" / "house.glb";
    const auto time = fs::last_write_time(file);
    gltf.writeGlb(file);
    test::markRewritten(file, time);
    session.refreshResources();

    // Door остался в .meta, но в файле его больше нет.
    const auto& resources = session.project()->resources();
    CHECK(resources.subresources(model).contains("mesh:Door"));
    const auto meshes = resourceChoices(MeshData::kResourceKind, {}, &resources, session.resources());
    REQUIRE(meshes.size() == builtinMeshes().size() + 1);
    CHECK(meshes.back().id == frame);
    CHECK(resourceForField(MeshData::kResourceKind, {}, model, &resources, session.resources()) == frame);
}

TEST_CASE_FIXTURE(
    Fixture,
    "ResourceEditing: an edit reaches the cache at once, the file is written when it ends or twice a second"
)
{
    ProjectFiles files(*session.project());
    const auto created = files.createMaterial({}, "Wood", MaterialData{});
    REQUIRE(created);
    const ResourceId wood = session.project()->resources().id(*created);
    const fs::path file = directory / *created;
    const auto onDisk = [&] {
        std::string error;

        return materialFromJson(*readJsonFile(file), error)->values;
    };
    ResourceEditing& editing = session.resourceEditing();
    REQUIRE(editing.find<MaterialData>(wood));
    const std::uint64_t revision = session.resources().get<MaterialData>(wood).revision;

    REQUIRE(editing.change<MaterialData>(wood, [](MaterialData& material) {
        material.values["roughness"] = {0.2f};
    }));
    CHECK(session.resources().get<MaterialData>(wood).revision > revision);
    CHECK(editing.find<MaterialData>(wood)->values.at("roughness")[0] == doctest::Approx(0.2f));
    CHECK(onDisk().empty());
    // Перетаскивание идёт: файл не пишется каждый кадр, но и не ждёт конца.
    editing.update(0.1f);
    CHECK(onDisk().empty());
    editing.update(1.0f / ResourceEditing::kWritesPerSecond);
    CHECK(onDisk().at("roughness")[0] == doctest::Approx(0.2f));

    REQUIRE(editing.change<MaterialData>(wood, [](MaterialData& material) {
        material.values["roughness"] = {0.7f};
    }));
    CHECK(editing.pending());
    REQUIRE(editing.finish());
    CHECK_FALSE(editing.pending());
    CHECK(onDisk().at("roughness")[0] == doctest::Approx(0.7f));
    CHECK_FALSE(editing.change<MaterialData>(builtin::kDefaultMaterial, [](MaterialData&) {
    }));
}

TEST_CASE_FIXTURE(Fixture, "ResourceEditing: a physics material made in Files is edited and written the same way")
{
    ProjectFiles files(*session.project());
    const NewResourceType& type = *findNewResourceType(PhysicsMaterialData::kResourceKind);
    const auto created = type.create(files, {}, "Ice", {serializer, {}});
    REQUIRE(created);
    CHECK(created->extension() == kPhysicsMaterialFileExtension);
    const ResourceId ice = session.project()->resources().id(*created);
    ResourceEditing& editing = session.resourceEditing();
    REQUIRE(editing.find<PhysicsMaterialData>(ice));
    CHECK(*editing.find<PhysicsMaterialData>(ice) == PhysicsMaterialData{});
    CHECK(editing.editable(ice));

    REQUIRE(editing.change<PhysicsMaterialData>(ice, [](PhysicsMaterialData& material) {
        material.friction = 0.05f;
        material.frictionCombine = PhysicsCombine::Minimum;
    }));
    REQUIRE(editing.finish());
    std::string error;
    const auto onDisk = physicsMaterialFromJson(*readJsonFile(directory / *created), error);
    REQUIRE(onDisk);
    CHECK(onDisk->friction == doctest::Approx(0.05f));
    CHECK(onDisk->frictionCombine == PhysicsCombine::Minimum);
    CHECK_FALSE(editing.editable(builtin::kDefaultPhysicsMaterial));
    CHECK_FALSE(editing.change<MaterialData>(ice, [](MaterialData&) {
    }));
}

TEST_CASE_FIXTURE(Fixture, "ResourceEditing: a terrain layer made in Files is edited and written to its file")
{
    ProjectFiles files(*session.project());
    const NewResourceType& type = *findNewResourceType(TerrainLayerData::kResourceKind);
    const auto created = type.create(files, {}, "Sand", {serializer, {}});
    REQUIRE(created);
    CHECK(created->extension() == kTerrainLayerFileExtension);
    const ResourceId sand = session.project()->resources().id(*created);
    ResourceEditing& editing = session.resourceEditing();
    REQUIRE(editing.find<TerrainLayerData>(sand));
    CHECK(*editing.find<TerrainLayerData>(sand) == TerrainLayerData{});
    CHECK(editing.editable(sand));

    REQUIRE(editing.change<TerrainLayerData>(sand, [](TerrainLayerData& layer) {
        layer.tiling = 8.0f;
        layer.triplanar = true;
    }));
    REQUIRE(editing.finish());
    std::string error;
    const auto onDisk = terrainLayerFromJson(*readJsonFile(directory / *created), error);
    REQUIRE(onDisk);
    CHECK(onDisk->tiling == doctest::Approx(8.0f));
    CHECK(onDisk->triplanar);
}

TEST_CASE_FIXTURE(
    Fixture,
    "MaterialPreview: a sphere with the material, its own camera, sun and sky, nothing from the scene"
)
{
    const std::size_t sceneNodes = session.scene().root()->children().size();
    MaterialPreview preview(services);
    const FrameData frame = preview.frame(builtin::kErrorMaterial, 1.0f);
    CHECK(frame.views.size() == 1);
    REQUIRE(frame.lights.size() == 1);
    CHECK(frame.lights[0].sun);
    REQUIRE(frame.drawItems.size() == 1);
    CHECK(frame.drawItems[0].meshId == builtin::kSphereMesh);
    CHECK(frame.materials[frame.drawItems[0].material].id == builtin::kErrorMaterial);
    REQUIRE(frame.environment.sky);
    CHECK(frame.materials[*frame.environment.sky].id == builtin::kDefaultSkyMaterial);
    CHECK(session.scene().root()->children().size() == sceneNodes);

    // Материал неба - небо превью, сфера белая.
    const FrameData sky = preview.frame(builtin::kGradientSkyMaterial, 1.0f);
    REQUIRE(sky.environment.sky);
    CHECK(sky.materials[*sky.environment.sky].id == builtin::kGradientSkyMaterial);
    REQUIRE(sky.drawItems.size() == 1);
    CHECK(sky.materials[sky.drawItems[0].material].id == builtin::kDefaultMaterial);
}

TEST_CASE_FIXTURE(
    Fixture,
    "A material dropped on an object goes into the slot of the submesh under the cursor, one undo step"
)
{
    // Далеко от того, что уже есть в новой сцене.
    const Vec3 away(100.0f, 0.0f, 0.0f);
    Node* cube = session.editing().addResource(builtin::kCubeMesh, nullptr, away);
    REQUIRE(cube);
    auto* renderer = cube->getComponent<MeshRenderer>();
    REQUIRE(renderer);
    const Ray ray{away + Vec3(0.0f, 0.0f, 5.0f), Vec3(0.0f, 0.0f, -1.0f)};

    REQUIRE(session.editing().dropMaterial(ray, {builtin::kErrorMaterial}));
    CHECK(renderer->materials() == std::vector<ResourceRef>{{builtin::kErrorMaterial}});
    // Тот же материал ещё раз - не правка.
    CHECK_FALSE(session.editing().dropMaterial(ray, {builtin::kErrorMaterial}));
    // Мимо объектов - ничего.
    CHECK_FALSE(session.editing().dropMaterial({Vec3(-100.0f), Vec3(0.0f, -1.0f, 0.0f)}, {builtin::kDefaultMaterial}));
    // Материал неба слоту меша не подходит.
    CHECK_FALSE(session.editing().dropMaterial(ray, {builtin::kDefaultSkyMaterial}));
    CHECK(renderer->materials() == std::vector<ResourceRef>{{builtin::kErrorMaterial}});

    const NodeId cubeId = cube->id();
    REQUIRE(session.undo());
    renderer = session.findNode(cubeId)->getComponent<MeshRenderer>();
    CHECK(renderer->materials().empty());
}

TEST_CASE_FIXTURE(Fixture, "Noise: a noise and its texture made in Files; editing either rebuilds the texture")
{
    constexpr int kSide = 32;
    ProjectFiles files(*session.project());
    const auto noiseFile = findNewResourceType(NoiseData::kResourceKind)->create(files, {}, "Hills", {serializer, {}});
    const auto textureFile = findNewResourceType(kNoiseTextureKind)->create(files, {}, "HillsMap", {serializer, {}});
    REQUIRE(noiseFile);
    REQUIRE(textureFile);
    CHECK(noiseFile->extension() == kNoiseFileExtension);
    CHECK(textureFile->extension() == kNoiseTextureFileExtension);
    const ResourceId noise = session.project()->resources().id(*noiseFile);
    const ResourceId texture = session.project()->resources().id(*textureFile);
    CHECK(session.resources().kindOf(*textureFile) == kinds::kTexture);

    // Текстура берёт общий шум.
    NoiseTextureEditing& textureEditing = session.noiseTextureEditing();
    REQUIRE(textureEditing.settings(texture));
    CHECK(*textureEditing.settings(texture) == NoiseTextureSettings{});
    NoiseTextureSettings shared{.width = kSide, .height = kSide};
    shared.noise.id = noise;
    textureEditing.change(texture, shared);
    CHECK(textureEditing.pending());
    REQUIRE(textureEditing.finish());
    const auto first = session.resources().get<TextureData>(texture);
    REQUIRE(first);
    CHECK(first.data->width == kSide);
    CHECK(first.data->pixels == buildNoiseTexture(shared, Noise(NoiseSettings{})).pixels);

    // Правка шума в инспекторе перестраивает текстуру после записи файла.
    ResourceEditing& editing = session.resourceEditing();
    CHECK(editing.editable(noise));
    const NoiseSettings reseeded{.kind = NoiseKind::Perlin, .seed = 9};
    REQUIRE(editing.change<NoiseData>(noise, [&](NoiseData& data) {
        data.settings = reseeded;
    }));
    REQUIRE(editing.finish());
    const auto second = session.resources().get<TextureData>(texture);
    REQUIRE(second);
    CHECK(second.revision > first.revision);
    CHECK(second.data->pixels == buildNoiseTexture(shared, Noise(reseeded)).pixels);
}

TEST_CASE_FIXTURE(Fixture, "Noise: fields the record does not have stay in the file when it is written")
{
    const fs::path file = directory / "Clouds.ynoise";
    nlohmann::json document = noiseToJson(NoiseSettings{});
    document["fromNewerVersion"] = 5;
    REQUIRE(writeJsonFile(file, document));
    REQUIRE(writeNoiseFile(file, NoiseSettings{.seed = 4}));
    const auto written = readJsonFile(file);
    REQUIRE(written);
    CHECK((*written)["fromNewerVersion"] == 5);
    CHECK((*written)["seed"] == 4);

    const fs::path textureFile = directory / "Clouds.ynoisetex";
    NoiseTextureSettings own;
    REQUIRE(writeNoiseTextureFile(textureFile, own));
    NoiseTextureSettings shared;
    shared.noise.id = 0x1234;
    REQUIRE(writeNoiseTextureFile(textureFile, shared));
    std::string error;
    CHECK(noiseTextureFromJson(*readJsonFile(textureFile), error));
    CHECK_FALSE(readJsonFile(textureFile)->contains("settings"));
}

TEST_CASE("Resource folders: every folder with resources and the folders above it, sorted")
{
    const auto directory = test::freshDirectory("resource_folders");
    for (const char* file : {"levels/forest/a.ymat", "levels/b.ymat", "ui/c.ymat", "root.ymat"}) {
        test::writeFile(directory / file, "{}");
    }
    ResourceDatabase resources;
    resources.scan(directory);
    CHECK(resourceFolders(resources) == std::vector<std::string>{"levels", "levels/forest", "ui"});
}
