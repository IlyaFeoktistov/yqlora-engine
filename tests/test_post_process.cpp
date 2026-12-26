#include "EngineRegistry.hpp"
#include "RecordingDevice.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/reflection/PropertyBlend.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/render/FrameBuilder.hpp>
#include <yqlora/render/HistoryTextures.hpp>
#include <yqlora/render/PostProcess.hpp>
#include <yqlora/render/PostProcessSystem.hpp>
#include <yqlora/render/PostProcessVolume.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <array>
#include <string>

using namespace yqlora;

namespace {

constexpr float kBlendDistance = 4.0f;

struct Fixture {
    Fixture()
    {
        scene.createRoot<Node3D>("Root");
        camera = &scene.root()->addChild<Camera3D>("Camera");
    }

    PostProcessVolume& volume(const std::string& name, const ZoneShape& shape, int priority = 0)
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        auto& result = node.addComponent<PostProcessVolume>();
        result.shape = shape;
        result.priority = priority;

        return result;
    }

    PostProcessEffects settings() const
    {
        return scene.system<PostProcessSystem>()->settingsAt(*camera);
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    Camera3D* camera = nullptr;
};

const ZoneShape kEverywhere{.type = ZoneShapeType::Global};

} // namespace

TEST_CASE("PropertyBlend: numbers go linearly, whole numbers round, switches change at half")
{
    CHECK(std::get<float>(blendProperty(2.0f, 4.0f, 0.25f)) == doctest::Approx(2.5f));
    CHECK(std::get<Vec3>(blendProperty(Vec3(0.0f), Vec3(1.0f, 2.0f, 4.0f), 0.5f)) == Vec3(0.5f, 1.0f, 2.0f));
    CHECK(std::get<int>(blendProperty(0, 3, 0.5f)) == 2);
    CHECK(std::get<bool>(blendProperty(false, true, 0.49f)) == false);
    CHECK(std::get<bool>(blendProperty(false, true, 0.5f)) == true);
    CHECK(std::get<EnumValue>(blendProperty(EnumValue{0}, EnumValue{2}, 0.4f)).value == 0);
    CHECK(std::get<EnumValue>(blendProperty(EnumValue{0}, EnumValue{2}, 0.6f)).value == 2);
    // Вес вне 0..1 - как на краю.
    CHECK(std::get<float>(blendProperty(2.0f, 4.0f, 3.0f)) == doctest::Approx(4.0f));
}

TEST_CASE("PostProcess: a field without its override flag keeps the value below")
{
    PostProcessSettings above;
    above.effects.bloom.intensity = 0.5f;
    above.effects.bloom.scatter = 0.1f;
    above.setOverridden("bloom.intensity", true);
    const std::array layers{PostProcessLayer{&above}};

    const PostProcessEffects result = blendPostProcess({}, layers);
    CHECK(result.bloom.intensity == doctest::Approx(0.5f));
    CHECK(result.bloom.scatter == doctest::Approx(Bloom{}.scatter));

    // Путь, которого у эффектов нет (переименованное поле), пропускается.
    above.setOverridden("bloom.gone", true);
    CHECK(blendPostProcess({}, layers) == result);
}

TEST_CASE("PostProcess: set() changes the field and marks it overridden by its path")
{
    PostProcessSettings settings;
    settings.set(&PostProcessEffects::autoExposure, &AutoExposure::compensation, 1.5f);
    CHECK(settings.effects.autoExposure.compensation == doctest::Approx(1.5f));
    CHECK(settings.overridden("autoExposure.compensation"));
    CHECK(settings.overrides.size() == 1);

    settings.setOverridden("autoExposure.compensation", false);
    CHECK(settings.overrides.empty());
}

TEST_CASE_FIXTURE(Fixture, "PostProcess: the settings of a view without volumes equal the camera's")
{
    camera->postProcess().set(&PostProcessEffects::bloom, &Bloom::intensity, 0.2f);
    camera->postProcess().set(&PostProcessEffects::autoExposure, &AutoExposure::enabled, false);

    PostProcessEffects expected;
    expected.bloom.intensity = 0.2f;
    expected.autoExposure.enabled = false;
    CHECK(settings() == expected);
    // Тот же стек дают и виды кадра.
    CHECK(viewPostProcess(&scene, camera, camera->worldPosition()) == expected);
}

TEST_CASE_FIXTURE(Fixture, "PostProcess: two volumes blend by weight and priority")
{
    PostProcessVolume& high = volume("High", kEverywhere, 1);
    high.settings.set(&PostProcessEffects::bloom, &Bloom::intensity, 1.0f);
    high.weight = 0.5f;
    PostProcessVolume& low = volume("Low", kEverywhere, 0);
    low.settings.set(&PostProcessEffects::bloom, &Bloom::intensity, 0.5f);

    // Ниже лежит low целиком (0.5), поверх - high на половине веса.
    CHECK(settings().bloom.intensity == doctest::Approx(0.75f));

    low.priority = 2;
    // Теперь high (0.04 -> 0.52) под low целиком.
    CHECK(settings().bloom.intensity == doctest::Approx(0.5f));

    low.setEnabled(false);
    CHECK(settings().bloom.intensity == doctest::Approx((Bloom{}.intensity + 1.0f) * 0.5f));
}

TEST_CASE_FIXTURE(Fixture, "PostProcess: a camera outside a volume by half its blend distance gets half its weight")
{
    PostProcessVolume& box = volume(
        "Box",
        {.type = ZoneShapeType::Box, .size = Vec3(2.0f), .blendDistance = kBlendDistance}
    );
    box.settings.set(&PostProcessEffects::bloom, &Bloom::intensity, 1.0f);
    const float below = Bloom{}.intensity;

    camera->transform().setPosition(Vec3(0.0f));
    CHECK(settings().bloom.intensity == doctest::Approx(1.0f));
    camera->transform().setPosition(Vec3(1.0f + kBlendDistance * 0.5f, 0.0f, 0.0f));
    CHECK(settings().bloom.intensity == doctest::Approx((below + 1.0f) * 0.5f));
    camera->transform().setPosition(Vec3(1.0f + kBlendDistance * 2.0f, 0.0f, 0.0f));
    CHECK(settings().bloom.intensity == doctest::Approx(below));
}

TEST_CASE_FIXTURE(Fixture, "PostProcess: switches of a volume change at half of its weight")
{
    PostProcessVolume& global = volume("Global", kEverywhere);
    global.settings.set(&PostProcessEffects::autoExposure, &AutoExposure::enabled, false);
    global.settings.set(&PostProcessEffects::autoExposure, &AutoExposure::metering, ExposureMetering::Spot);

    global.weight = 0.4f;
    CHECK(settings().autoExposure.enabled);
    CHECK(settings().autoExposure.metering == AutoExposure{}.metering);
    global.weight = 0.6f;
    CHECK_FALSE(settings().autoExposure.enabled);
    CHECK(settings().autoExposure.metering == ExposureMetering::Spot);
}

TEST_CASE_FIXTURE(Fixture, "PostProcess: the editor view takes the volumes where it looks from")
{
    PostProcessVolume& sphere = volume(
        "Sphere",
        {.type = ZoneShapeType::Sphere, .radius = 1.0f, .blendDistance = 0.0f}
    );
    sphere.settings.set(&PostProcessEffects::bloom, &Bloom::enabled, false);
    camera->transform().setPosition(Vec3(10.0f, 0.0f, 0.0f));

    CHECK(settings().bloom.enabled);
    CHECK_FALSE(viewPostProcess(&scene, camera, Vec3(0.0f)).bloom.enabled);
}

TEST_CASE("HistoryTextures: a view reads what it wrote last frame, another view has its own history")
{
    test::RecordingDevice device;
    HistoryTextures history(device);
    const int target = 0;
    const rhi::TextureDesc desc{.format = rhi::Format::R32Float, .usage = rhi::kColorTarget | rhi::kSampled};

    const HistoryTextures::Acquired first = history.acquire({&target, 1, "exposure"}, desc);
    CHECK(first.fresh);
    CHECK(&first.previous != &first.current);
    // В том же кадре - те же текстуры.
    CHECK(&history.acquire({&target, 1, "exposure"}, desc).current == &first.current);
    history.endFrame();
    const HistoryTextures::Acquired second = history.acquire({&target, 1, "exposure"}, desc);
    CHECK_FALSE(second.fresh);
    CHECK(&second.previous == &first.current);
    CHECK(&second.current == &first.previous);
    // Та же камера в другой цели (окно сцены и окно игры) - своя история.
    const int otherTarget = 0;
    CHECK(&history.acquire({&otherTarget, 1, "exposure"}, desc).current != &second.current);

    // Пропущенный кадр - прошлое уже не прошлый кадр.
    history.endFrame();
    history.endFrame();
    CHECK(history.acquire({&target, 1, "exposure"}, desc).fresh);
    // Другой размер - новые текстуры с нуля.
    history.endFrame();
    CHECK(history.acquire({&target, 1, "exposure"}, {.width = 2, .format = desc.format, .usage = desc.usage}).fresh);

    for (std::uint64_t i = 0; i <= HistoryTextures::kUnusedFramesToKeep + 1; ++i) {
        history.endFrame();
    }
    CHECK(history.size() == 0);
}
