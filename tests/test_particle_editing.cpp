#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/editor/CurveEditing.hpp>
#include <yqlora/editor/ParticleEffectEditing.hpp>
#include <yqlora/editor/ProjectFiles.hpp>
#include <yqlora/editor/PropertyValues.hpp>
#include <yqlora/i18n/Localization.hpp>
#include <yqlora/particles/ParticleEffect.hpp>
#include <yqlora/particles/ParticleEffectFile.hpp>
#include <yqlora/particles/ParticleModules.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/ResourceCache.hpp>

#include <algorithm>
#include <optional>
#include <string>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

// Номер поля записи по имени.
std::size_t fieldIndex(const Property& record, std::string_view name)
{
    const auto& fields = record.fields();
    const auto it = std::ranges::find(fields, name, &Property::name);
    REQUIRE(it != fields.end());

    return static_cast<std::size_t>(it - fields.begin());
}

} // namespace

TEST_CASE("Curve editing: keys stay sorted, a moved key reports its new place, Free keeps the shape")
{
    Curve curve;
    CHECK(addCurveKey(curve, 0.5f, 1.0f) == 0);
    CHECK(addCurveKey(curve, 0.0f, 0.0f) == 0);
    CHECK(addCurveKey(curve, 1.0f, 2.0f) == 2);
    CHECK(moveCurveKey(curve, 0, 0.8f, 3.0f) == 1);
    CHECK(curve.keys[1].value == doctest::Approx(3.0f));
    CHECK(std::ranges::is_sorted(curve.keys, std::less{}, &CurveKey::time));

    const float before = evaluate(curve, 0.65f);
    setCurveKeyTangent(curve, 1, CurveTangent::Free);
    CHECK(curve.keys[1].tangent == CurveTangent::Free);
    CHECK(evaluate(curve, 0.65f) == doctest::Approx(before));

    removeCurveKey(curve, 1);
    CHECK(curve.keys.size() == 2);
    removeCurveKey(curve, 10);
    CHECK(curve.keys.size() == 2);
}

TEST_CASE("Curve editing: the view holds the curve and zero, keys are found near the pointer")
{
    Curve curve;
    addCurveKey(curve, 0.0f, 2.0f);
    addCurveKey(curve, 1.0f, 5.0f);
    const CurveView view = fitCurveView(curve);
    CHECK(view.valueMin <= 0.0f);
    CHECK(view.valueMax >= 5.0f);
    const Vec2 share = view.toShare({1.0f, 5.0f});
    CHECK(view.fromShare(share).y == doctest::Approx(5.0f));
    CHECK(curveKeyAt(curve, view, share, 0.05f) == std::optional<std::size_t>(1));
    CHECK_FALSE(curveKeyAt(curve, view, {0.5f, 0.5f}, 0.05f));

    const CurveView flat = fitCurveView(constantCurve(1.0f));
    CHECK(flat.valueMax - flat.valueMin >= kMinCurveSpan);
}

TEST_CASE("Gradient editing: a new key takes the colour already there, keys move in order")
{
    Gradient gradient;
    gradient.colors = {{.time = 0.0f, .color = Vec3(0.0f)}, {.time = 1.0f, .color = Vec3(1.0f)}};
    const std::size_t added = addGradientColorKey(gradient, 0.5f);
    CHECK(added == 1);
    CHECK(gradient.colors[1].color.r == doctest::Approx(0.5f));
    CHECK(moveGradientColorKey(gradient, 1, 0.9f) == 1);
    CHECK(moveGradientColorKey(gradient, 1, 1.5f) == 2);
    CHECK(addGradientAlphaKey(gradient, 0.3f) == 0);
    CHECK(gradient.alphas[0].alpha == doctest::Approx(1.0f));
    removeGradientAlphaKey(gradient, 0);
    CHECK(gradient.alphas.empty());
    removeGradientColorKey(gradient, 0);
    CHECK(gradient.colors.size() == 2);
}

TEST_CASE("Property values: fields of a record follow shownWhen, curves and gradients are recognised")
{
    const Property& value = recordProperty<ParticleFloat>();
    RecordValue range = PropertyStorage<ParticleFloat>::store(rangeValue(1.0f, 2.0f));
    CHECK(recordFieldShown(value, range, fieldIndex(value, "min")));
    CHECK_FALSE(recordFieldShown(value, range, fieldIndex(value, "constant")));
    CHECK_FALSE(recordFieldShown(value, range, fieldIndex(value, "curve")));
    const RecordValue constant = PropertyStorage<ParticleFloat>::store(constantValue(1.0f));
    CHECK(recordFieldShown(value, constant, fieldIndex(value, "constant")));

    CHECK(isCurveProperty(value.fields()[fieldIndex(value, "curve")]));
    const Property& color = recordProperty<ParticleColor>();
    CHECK(isGradientProperty(color.fields()[fieldIndex(color, "gradient")]));
    CHECK_FALSE(isCurveProperty(color));
}

TEST_CASE("Particle effect editing: the add menu offers missing modules, added ones take their defaults")
{
    ParticleEffectData effect = newParticleEffect();
    const auto offered = modulesToAdd(effect);
    CHECK(std::ranges::none_of(offered, [](const ParticleModuleType* type) {
        return type->name == EmissionModule::kModuleName;
    }));
    const auto gravity = std::ranges::find(offered, GravityModule::kModuleName, &ParticleModuleType::name);
    REQUIRE(gravity != offered.end());
    const std::size_t index = addModule(effect, **gravity);
    CHECK(findParticleModule<GravityModule>(effect) == GravityModule{});
    CHECK(moduleType(effect, index) == *gravity);
    removeModule(effect, index);
    CHECK_FALSE(findParticleModule<GravityModule>(effect));

    ParticleModule unknown;
    unknown.type = "Lightning";
    unknown.unknownSource = R"({"type":"Lightning"})";
    effect.modules.push_back(unknown);
    CHECK(moduleType(effect, effect.modules.size() - 1) == nullptr);
}

TEST_CASE("Particle effect editing: every module and its fields have names and help in every language")
{
    Localization en(YQLORA_LOCALES_DIR);
    Localization ru(YQLORA_LOCALES_DIR);
    REQUIRE(en.load("en"));
    REQUIRE(ru.load("ru"));
    const auto check = [&](const Property& record) {
        for (const Property& field : record.fields()) {
            CAPTURE(field.helpKey());
            CHECK(en.has(field.helpKey()));
            CHECK(ru.has(field.helpKey()));
        }
    };
    for (const ParticleModuleType& type : particleModuleTypes()) {
        CAPTURE(type.name);
        CHECK(ru.has("particleModule." + std::string(type.name)));
        check(*type.fields);
    }
    check(recordProperty<ParticleEffectData>());
}

TEST_CASE("ProjectFiles: a new particle effect is written as the starting effect")
{
    test::EngineRegistry registry;
    const auto directory = test::freshDirectory("particle effect files");
    REQUIRE(Project::create(directory, "Game", registry));
    auto project = Project::open(directory, registry);
    REQUIRE(project);
    ProjectFiles files(*project);
    const auto created = files.createParticleEffect({}, "Sparks", newParticleEffect());
    REQUIRE(created);
    CHECK(*created == std::filesystem::path("Sparks.yparticles"));
    CHECK(project->resources().id(*created) != 0);
    CHECK_FALSE(files.createParticleEffect({}, "Sparks", newParticleEffect()));
}
