#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/PostProcessEditing.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/render/FrameBuilder.hpp>
#include <yqlora/render/PostProcessVolume.hpp>
#include <yqlora/render/RenderSystem.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>

#include <algorithm>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

struct Fixture {
    Fixture()
    {
        scene.createRoot<Node3D>("Root");
        camera = &scene.root()->addChild<Camera3D>("Camera");
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    Camera3D* camera = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(
    Fixture,
    "Post-processing editor: an override of a camera starts from the project, of a volume from the camera"
)
{
    REQUIRE(scene.system<RenderSystem>()->mainCamera() == camera);
    camera->postProcess().set(&PostProcessEffects::bloom, &Bloom::intensity, 0.3f);

    // Под камерой - только настройки проекта.
    PostProcessSettings& own = camera->postProcess();
    own.setOverridden("bloom.intensity", false);
    own.overrideFrom("bloom.intensity", postProcessBelow(scene, PostProcessLayerOwner::Camera));
    CHECK(own.effects.bloom.intensity == doctest::Approx(Bloom{}.intensity));

    // Под объёмом - и камера: включённое поле объёма картинку не меняет.
    own.set(&PostProcessEffects::bloom, &Bloom::intensity, 0.3f);
    auto& volume = scene.root()->addChild<Node3D>("Volume").addComponent<PostProcessVolume>();
    volume.shape = {.type = ZoneShapeType::Global};
    const PostProcessEffects before = viewPostProcess(&scene, camera, camera->worldPosition());
    volume.settings.overrideFrom("bloom.intensity", postProcessBelow(scene, PostProcessLayerOwner::Volume));
    CHECK(volume.settings.effects.bloom.intensity == doctest::Approx(0.3f));
    CHECK(viewPostProcess(&scene, camera, camera->worldPosition()) == before);
}

TEST_CASE_FIXTURE(Fixture, "Post-processing editor: a created volume is a node named by its type with that component")
{
    CHECK(volumeTypes().size() == 3);
    for (const std::string_view type : volumeTypes()) {
        CAPTURE(type);
        const std::unique_ptr<Node3D> node = makeVolumeNode(registry, type);
        REQUIRE(node);
        CHECK(node->name() == type);
        const auto& components = node->components();
        CHECK(std::ranges::any_of(components, [&](const auto& component) {
            return component->typeName() == type;
        }));
    }
    CHECK_FALSE(makeVolumeNode(registry, "Nothing"));
}
