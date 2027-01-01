#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/ClothEditing.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/SceneEditing.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/Cloth.hpp>
#include <yqlora/physics/PhysicsWorldAccess.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/render/PrimitiveMeshes.hpp>
#include <yqlora/render/RuntimeMeshes.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/scripting/GameModule.hpp>

#include <glm/geometric.hpp>

#include <vector>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

// Клеток на сторону ткани: 9 x 9 частиц, шаг 0.25 м на ткани 2 x 2 м.
constexpr std::uint32_t kCells = 8;
constexpr float kSide = 2.0f;
constexpr float kFrame = 1.0f / 60.0f;

struct Fixture {
    Fixture()
    {
        Scene& scene = session.scene();
        auto* root = static_cast<Node3D*>(session.editing().createNode(*registry.find("Node3D"), nullptr));
        auto& node = root->addChild<Node3D>("Flag");
        node.transform().setPosition({0.0f, 3.0f, 0.0f});
        node.transform().setScale(Vec3(kSide));
        node.addComponent<MeshRenderer>().setMesh(addRuntimeMesh(services, makePlaneGrid(kCells)));
        cloth = &node.addComponent<Cloth>();
        scene.updateTransforms();
        session.selection().select(node.id());
        REQUIRE(editing().target() == cloth);
    }

    ClothEditing& editing()
    {
        return session.clothEditing();
    }

    // Луч сверху вниз в точку ткани (x, z).
    static Ray down(float x, float z)
    {
        return {{x, 10.0f, z}, {0.0f, -1.0f, 0.0f}};
    }

    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
    Cloth* cloth = nullptr;
};

} // namespace

TEST_CASE("Cloth brush: a dab pulls the weights under it toward its value by the falloff")
{
    const std::vector<Vec3> particles{{0.0f, 0.0f, 0.0f}, {0.1f, 0.0f, 0.0f}, {0.2f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}};
    const ClothPinBrush brush{.size = 0.25f, .value = 0.0f};
    const std::vector<float> painted = paintPinWeights({}, particles, Vec3(0.0f), brush);
    REQUIRE(painted.size() == 3);
    CHECK(painted[0] == doctest::Approx(0.0f));
    // Дальше от середины - ближе к прежнему весу.
    CHECK(painted[1] > painted[0]);
    CHECK(painted[2] > painted[1]);
    CHECK(painted[2] < kFreeWeight);
    CHECK(clothBrushFalloff(0.25f, 0.25f) == 0.0f);
    CHECK(clothBrushFalloff(0.0f, 0.25f) == 1.0f);

    // Кисть со значением 1 освобождает, и свободный хвост списка уходит.
    const std::vector<float> freed = paintPinWeights(painted, particles, Vec3(0.2f, 0.0f, 0.0f), {0.5f, kFreeWeight});
    CHECK(freed.size() < painted.size());
}

TEST_CASE_FIXTURE(Fixture, "Cloth editing: a stroke paints the weights under the brush and is one undo step")
{
    editing().painting = true;
    editing().brush = {.size = 0.3f, .value = 0.0f};
    // Частица 0 - угол (-1, 3, -1): верхний ряд ткани по z = -1.
    REQUIRE(editing().beginStroke(down(-0.95f, -0.95f)));
    editing().continueStroke(down(0.0f, -0.95f));
    editing().continueStroke(down(0.95f, -0.95f));
    REQUIRE(editing().endStroke());
    CHECK(cloth->pinWeight(0) < 0.2f);
    CHECK(cloth->pinWeight(static_cast<int>(kCells) / 2) < 0.2f);
    CHECK(cloth->pinWeight(static_cast<int>(kCells)) < 0.2f);
    // Нижний ряд кисть не задела.
    CHECK(cloth->pinWeight(static_cast<int>(kCells * (kCells + 1))) == kFreeWeight);

    REQUIRE(session.undo());
    CHECK(cloth->pinWeights().empty());
    REQUIRE(session.redo());
    CHECK(cloth->pinWeight(0) < 0.2f);

    SUBCASE("a stroke off the cloth does not start")
    {
        CHECK_FALSE(editing().beginStroke(down(5.0f, 5.0f)));
        CHECK_FALSE(editing().endStroke());
    }
}

TEST_CASE_FIXTURE(Fixture, "Cloth editing: a preset sets its values and nothing else, in one undo step")
{
    cloth->setPinDistance(0.42f);
    cloth->setPinWeight(3, 0.0f);
    cloth->setSimulateDistance(12.0f);
    cloth->setCollideWithCharacters(false);
    REQUIRE(editing().applyPreset(ClothPreset::Net));
    CHECK(cloth->shearStiffness() == 0.0f);
    CHECK(cloth->bendStiffness() == 0.0f);
    CHECK(cloth->massPerArea() == doctest::Approx(0.1f));
    CHECK(cloth->pinDistance() == doctest::Approx(0.42f));
    CHECK(cloth->pinWeight(3) == kPinnedWeight);
    CHECK(cloth->simulateDistance() == doctest::Approx(12.0f));
    CHECK_FALSE(cloth->collideWithCharacters());

    REQUIRE(session.undo());
    CHECK(cloth->shearStiffness() == doctest::Approx(0.9f));
}

TEST_CASE_FIXTURE(Fixture, "Cloth editing: the preview runs the cloth in the edited scene and gives back its rest pose")
{
    cloth->pin(0, {});
    const auto& renderer = *static_cast<Node3D*>(cloth->owner())->getComponent<MeshRenderer>();
    const ResourceRef own = renderer.mesh();
    const bool modified = session.modified();
    editing().setPreviewing(true);
    for (int i = 0; i < 60; ++i) {
        editing().update(kFrame);
    }
    REQUIRE(cloth->vertexCount() == static_cast<int>((kCells + 1) * (kCells + 1)));
    // Свободный угол упал, закреплённый на месте.
    CHECK(cloth->vertexPosition(static_cast<int>(kCells * (kCells + 2))).y < 2.5f);
    CHECK(glm::length(cloth->vertexPosition(0) - Vec3(-1.0f, 3.0f, -1.0f)) < 1e-3f);
    CHECK(renderer.drawnMesh() != own);
    // Сцена не играет, и просмотр её не правит.
    CHECK_FALSE(session.scene().playing());
    CHECK(session.modified() == modified);

    SUBCASE("reset starts from the rest pose again")
    {
        editing().resetPreview();
        editing().update(kFrame);
        CHECK(cloth->vertexPosition(static_cast<int>(kCells * (kCells + 2))).y > 2.9f);
    }
    SUBCASE("changing the selection stops it")
    {
        session.selection().clear();
        editing().update(kFrame);
        CHECK_FALSE(editing().previewing());
        CHECK(cloth->vertexCount() == 0);
        CHECK(renderer.drawnMesh() == own);
    }
}
