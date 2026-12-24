#include "EngineRegistry.hpp"
#include "LoadFile.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/blockout/BlockoutShape.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/BlockoutEditing.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/ModelExport.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/import/GltfLoader.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/material/MaterialData.hpp>
#include <yqlora/model/ModelData.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceLoader.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scripting/GameModule.hpp>

#include <map>
#include <string>
#include <vector>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

struct Fixture {
    Fixture()
    {
        std::string error;
        auto project = createProject(test::freshDirectory("model_export"), "Game", serializer, error);
        REQUIRE(project);
        REQUIRE(session.open(std::move(*project)));
    }

    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "Save as model: the .gltf loads back with a mesh per shape, the same bounds and colours")
{
    BlockDraft floorDraft;
    floorDraft.size = {6.0f, 0.5f, 4.0f};
    Node* floor = createBlock(session, floorDraft, builtin::kBlockoutFloorMaterial);
    BlockDraft crateDraft;
    crateDraft.position = {2.0f, 0.5f, 1.0f};
    crateDraft.size = {1.0f, 1.0f, 1.0f};
    Node* crate = createBlock(session, crateDraft, builtin::kBlockoutRedMaterial);
    REQUIRE(floor);
    REQUIRE(crate);
    const std::vector<NodeId> selected{floor->id(), crate->id()};
    const auto written = saveAsModel(session, selected, "models", "Level");
    REQUIRE(written);
    CHECK(*written == std::filesystem::path("models") / "Level.gltf");
    const auto file = session.project()->directory() / *written;
    CHECK(std::filesystem::exists(file));
    CHECK(std::filesystem::exists(std::filesystem::path(file).replace_extension(".bin")));
    // Сразу виден в проекте.
    CHECK(session.project()->resources().id(*written) != 0);
    // Имя занято - не перезаписывается.
    CHECK_FALSE(saveAsModel(session, selected, "models", "Level"));

    const LoadResult result = test::loadFile(GltfLoader{}, file);
    REQUIRE(result.error.empty());
    const ModelData* model = nullptr;
    std::vector<const MeshData*> meshes;
    std::vector<const MaterialData*> materials;
    for (const LoadedResource& resource : result.resources) {
        if (resource.kind == ModelData::kResourceKind) {
            model = static_cast<const ModelData*>(resource.data.get());
        } else if (resource.kind == MeshData::kResourceKind) {
            meshes.push_back(static_cast<const MeshData*>(resource.data.get()));
        } else if (resource.kind == MaterialData::kResourceKind) {
            materials.push_back(static_cast<const MaterialData*>(resource.data.get()));
        }
    }
    REQUIRE(model);
    REQUIRE(model->nodes.size() == 2);
    REQUIRE(meshes.size() == 2);
    CHECK(model->nodes[1].position == Vec3(2.0f, 0.5f, 1.0f));
    const auto* floorShape = floor->getComponent<BlockoutShape>();
    CHECK(meshes[0]->bounds.min == floorShape->boundsMin());
    CHECK(meshes[0]->bounds.max == floorShape->boundsMax());
    CHECK(meshes[1]->bounds.max.y == doctest::Approx(1.0f));

    // Цвета материалов - те же, что у материалов блокаута (в файлах sRGB).
    REQUIRE(materials.size() == 2);
    const auto colourOf = [&](ResourceId id) {
        return session.resources().find<MaterialData>(id)->values.at("baseColor");
    };
    const std::vector<float> red = colourOf(builtin::kBlockoutRedMaterial);
    const std::vector<float>& exported = materials[1]->values.at("baseColor");
    REQUIRE(exported.size() >= 3);
    for (int i = 0; i < 3; ++i) {
        CHECK(exported[i] == doctest::Approx(red[i]).epsilon(0.01));
    }
}
