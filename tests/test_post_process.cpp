#include "EngineRegistry.hpp"
#include "RecordingDevice.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/reflection/PropertyBlend.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/render/ColorGrading.hpp>
#include <yqlora/render/ColorLut.hpp>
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

TEST_CASE("PostProcess: turning an override on takes the value below as the starting one")
{
    PostProcessEffects below;
    below.bloom.intensity = 0.3f;
    below.vignette.color = Vec3(0.2f, 0.1f, 0.0f);
    PostProcessSettings settings;
    settings.overrideFrom("bloom.intensity", below);
    settings.overrideFrom("vignette.color", below);
    CHECK(settings.overridden("bloom.intensity"));
    CHECK(settings.effects.bloom.intensity == doctest::Approx(0.3f));
    CHECK(settings.effects.vignette.color == below.vignette.color);
    // Других полей это не касается, и картинка с этим слоем та же.
    CHECK(settings.effects.bloom.scatter == Bloom{}.scatter);
    const std::array layers{PostProcessLayer{&settings}};
    CHECK(blendPostProcess(below, layers) == below);

    // Уже заменённое поле своё значение не теряет.
    settings.effects.bloom.intensity = 0.9f;
    settings.overrideFrom("bloom.intensity", below);
    CHECK(settings.effects.bloom.intensity == doctest::Approx(0.9f));
    // Пути, которого нет у эффектов, в замены не попадают.
    settings.overrideFrom("bloom.nothing", below);
    CHECK_FALSE(settings.overridden("bloom.nothing"));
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

TEST_CASE("ColorGrading: neutral settings bake an identity table, saturation 0 bakes grey")
{
    constexpr int kSize = 8;
    const std::vector<Vec4> identity = bakeColorGrading({}, nullptr, kSize);
    REQUIRE(identity.size() == std::size_t(kSize * kSize * kSize));
    for (int b = 0; b < kSize; ++b) {
        for (int g = 0; g < kSize; ++g) {
            for (int r = 0; r < kSize; ++r) {
                const Vec4& value = identity[static_cast<std::size_t>((b * kSize + g) * kSize + r)];
                CHECK(value.r == doctest::Approx(float(r) / (kSize - 1)).epsilon(1e-4));
                CHECK(value.g == doctest::Approx(float(g) / (kSize - 1)).epsilon(1e-4));
                CHECK(value.b == doctest::Approx(float(b) / (kSize - 1)).epsilon(1e-4));
            }
        }
    }
    for (const Vec4& value : bakeColorGrading({.saturation = 0.0f}, nullptr, kSize)) {
        CHECK(value.r == doctest::Approx(value.g).epsilon(1e-4));
        CHECK(value.g == doctest::Approx(value.b).epsilon(1e-4));
    }
    // Теплее - красный выше синего у серого.
    const Vec3 warm = gradeColor({.temperature = 50.0f}, nullptr, Vec3(0.5f));
    CHECK(warm.r > warm.b);
}

TEST_CASE("ColorLut: a .cube file loads and is applied over the grading")
{
    const std::string text = "TITLE \"invert\"\n"
                             "# Обратные цвета\n"
                             "LUT_3D_SIZE 2\n"
                             "DOMAIN_MIN 0 0 0\n"
                             "DOMAIN_MAX 1 1 1\n"
                             "1 1 1\n0 1 1\n1 0 1\n0 0 1\n"
                             "1 1 0\n0 1 0\n1 0 0\n0 0 0\n";
    std::string error;
    const std::optional<ColorLutData> lut = parseCubeLut(text, error);
    REQUIRE_MESSAGE(lut, error);
    CHECK(lut->size == 2);
    CHECK(sampleColorLut(*lut, Vec3(0.25f, 0.5f, 1.0f)) == Vec3(0.75f, 0.5f, 0.0f));

    const ColorGrading graded{.enabled = true, .lut = {1}, .lutIntensity = 1.0f};
    const Vec3 inverted = gradeColor(graded, &*lut, Vec3(0.2f, 0.4f, 0.6f));
    CHECK(inverted.r == doctest::Approx(0.8f).epsilon(1e-4));
    CHECK(inverted.b == doctest::Approx(0.4f).epsilon(1e-4));
    // Половина таблицы - середина между цветом и обратным.
    const ColorGrading half{.enabled = true, .lut = {1}, .lutIntensity = 0.5f};
    CHECK(gradeColor(half, &*lut, Vec3(0.2f)).r == doctest::Approx(0.5f).epsilon(1e-4));

    CHECK_FALSE(parseCubeLut("LUT_3D_SIZE 2\n0 0 0\n", error));
    CHECK_FALSE(parseCubeLut("LUT_1D_SIZE 4\n", error));
}

TEST_CASE_FIXTURE(Fixture, "PostProcess: an own effect blends its intensity by the weight of the volume")
{
    const PostProcessEffect pulse{.material = {77}, .intensity = 0.8f};
    PostProcessVolume& global = volume("Global", kEverywhere);
    global.settings.effects.custom.push_back(pulse);
    global.weight = 0.5f;
    REQUIRE(settings().custom.size() == 1);
    CHECK(settings().custom.front().intensity == doctest::Approx(0.4f));

    // Тот же материал у камеры: один эффект, доля камеры под объёмом.
    camera->postProcess().effects.custom.push_back({.material = {77}, .intensity = 0.2f});
    REQUIRE(settings().custom.size() == 1);
    CHECK(settings().custom.front().intensity == doctest::Approx(0.5f));
    global.weight = 0.0f;
    CHECK(settings().custom.front().intensity == doctest::Approx(0.2f));
}
