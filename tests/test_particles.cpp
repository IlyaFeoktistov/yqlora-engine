#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/material/MaterialData.hpp>
#include <yqlora/material/MaterialFile.hpp>
#include <yqlora/math/Random.hpp>
#include <yqlora/noise/NoiseFile.hpp>
#include <yqlora/particles/ParticleEffect.hpp>
#include <yqlora/particles/ParticleEffectFile.hpp>
#include <yqlora/particles/ParticleEmitter.hpp>
#include <yqlora/particles/ParticleModules.hpp>
#include <yqlora/particles/ParticleSimulation.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/PhysicsSettings.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/reflection/ObjectAccess.hpp>
#include <yqlora/render/DecalSystem.hpp>
#include <yqlora/render/FrameExtract.hpp>
#include <yqlora/render/FrameMaterials.hpp>
#include <yqlora/render/TextureData.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/resource/ResourceDatabase.hpp>
#include <yqlora/resource/ResourceReferences.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/splines/Spline.hpp>
#include <yqlora/wind/WindZone.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;
constexpr int kFramesPerSecond = 60;
constexpr int kSeed = 1234;
constexpr int kRgbaChannels = 4;
constexpr int kAlphaChannel = 3;

// Эффект без непрерывного рождения: частицы появляются только вспышками и emit.
ParticleEffectData quietEffect()
{
    ParticleEffectData effect;
    EmissionModule emission;
    emission.rate = constantValue(0.0f);
    effect.modules.push_back(makeParticleModule(emission));

    return effect;
}

ParticleEffectData burstEffect(int count, float lifetime, float speed = 0.0f)
{
    ParticleEffectData effect;
    effect.loop = false;
    effect.duration = 1.0f;
    EmissionModule emission;
    emission.rate = constantValue(0.0f);
    emission.bursts.push_back({.time = 0.0f, .count = count});
    StartModule start;
    start.lifetime = constantValue(lifetime);
    start.speed = constantValue(speed);
    effect.modules.push_back(makeParticleModule(emission));
    effect.modules.push_back(makeParticleModule(start));

    return effect;
}

// Огонь: случайные значения всюду, где они бывают.
ParticleEffectData randomEffect()
{
    ParticleEffectData effect;
    EmissionModule emission;
    emission.rate = rangeValue(40.0f, 80.0f);
    StartModule start;
    start.lifetime = rangeValue(0.5f, 1.5f);
    start.speed = rangeValue(1.0f, 3.0f);
    start.size = rangeValue(0.1f, 0.3f);
    VelocityOverLifetimeModule drift;
    drift.x = rangeValue(-1.0f, 1.0f);
    effect.modules.push_back(makeParticleModule(emission));
    effect.modules.push_back(makeParticleModule(ShapeModule{}));
    effect.modules.push_back(makeParticleModule(start));
    effect.modules.push_back(makeParticleModule(drift));

    return effect;
}

struct Fixture {
    Fixture()
    {
        REQUIRE(Project::create(directory, "Game", registry));
        project.emplace(*Project::open(directory, registry));
        services.setProject(&*project);
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
    }

    ~Fixture()
    {
        services.setProject(nullptr);
    }

    // Эффект в файл проекта; его ID.
    ResourceId effect(const std::string& name, const ParticleEffectData& data)
    {
        const std::string file = name + std::string(kParticleEffectFileExtension);
        REQUIRE(writeParticleEffectFile(directory / file, data));
        const ResourceId id = project->resources().add(directory / file);
        REQUIRE(id != 0);

        return id;
    }

    ParticleEmitter& emitter(ResourceId effect, int seed = kSeed, const std::string& name = "Emitter")
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        auto& emitter = node.addComponent<ParticleEmitter>();
        emitter.setEffect({effect});
        emitter.setSeed(seed);

        return emitter;
    }

    void run(float seconds)
    {
        for (int i = 0; i < static_cast<int>(seconds * kFramesPerSecond); ++i) {
            scene.advance(kFrame);
        }
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    std::filesystem::path directory = test::freshDirectory("particles");
    std::optional<Project> project;
    Scene scene{services};
};

Vec3 worldPosition(const ParticleEmitter& emitter, std::size_t index)
{
    return Vec3(emitter.particlesToWorld() * Vec4(emitter.particles().positions[index], 1.0f));
}

} // namespace

TEST_CASE("Random: a seed gives the same numbers, values stay in their ranges")
{
    Random first(kSeed);
    Random second(kSeed);
    Random other(kSeed + 1);
    bool differs = false;
    for (int i = 0; i < 1000; ++i) {
        const std::uint32_t value = first.next();
        CHECK(value == second.next());
        differs = differs || value != other.next();
        const float unit = first.unit();
        second.unit();
        CHECK(unit >= 0.0f);
        CHECK(unit < 1.0f);
        const Vec3 direction = first.onUnitSphere();
        second.onUnitSphere();
        CHECK(glm::length(direction) == doctest::Approx(1.0f).epsilon(1e-4));
    }
    CHECK(differs);
    CHECK(hashUnit(7, 1) == hashUnit(7, 1));
    CHECK(hashUnit(7, 1) != hashUnit(7, 2));
}

TEST_CASE("ParticleEffect: the file keeps the fields, the modules and an unknown module as it was")
{
    ParticleEffectData effect = randomEffect();
    effect.maxParticles = 77;
    effect.space = ParticleSpace::Local;
    effect.modules.push_back(makeParticleModule(GravityModule{.scale = 0.3f}, false));
    ParticleModule unknown;
    unknown.type = "Lightning";
    unknown.unknownSource = R"({"type":"Lightning","forks":3})";
    effect.modules.push_back(unknown);

    std::string error;
    const auto loaded = particleEffectFromJson(particleEffectToJson(effect), error);
    REQUIRE(loaded);
    // Неизвестный модуль хранится текстом JSON: порядок ключей может стать другим.
    CHECK(nlohmann::json::parse(loaded->modules.back().unknownSource) == nlohmann::json::parse(unknown.unknownSource));
    ParticleEffectData known = *loaded;
    known.modules.back().unknownSource = unknown.unknownSource;
    CHECK(known == effect);
    CHECK(findParticleModule<GravityModule>(*loaded)->scale == doctest::Approx(0.3f));
    const nlohmann::json written = particleEffectToJson(*loaded);
    CHECK(written["modules"].back() == nlohmann::json::parse(R"({"type":"Lightning","forks":3})"));
}

TEST_CASE("ParticleEffect: missing fields take defaults, a wrong value is refused")
{
    std::string error;
    const auto empty = particleEffectFromJson(
        nlohmann::json::parse(R"({"version":1,"modules":[{"type":"Gravity"}]})"),
        error
    );
    REQUIRE(empty);
    CHECK(empty->duration == doctest::Approx(kDefaultParticleDuration));
    CHECK(findParticleModule<GravityModule>(*empty)->scale == doctest::Approx(1.0f));

    CHECK_FALSE(particleEffectFromJson(
        nlohmann::json::parse(R"({"version":1,"modules":[{"type":"Gravity","scale":"x"}]})"),
        error
    ));
    CHECK_FALSE(particleEffectFromJson(nlohmann::json::parse(R"({"version":1,"modules":[{"scale":1}]})"), error));
    CHECK_FALSE(particleEffectFromJson(nlohmann::json::parse(R"({"version":99})"), error));
}

TEST_CASE("ParticleEffect: references are the material, the mesh and meshes in modules")
{
    Fixture fixture;
    ParticleEffectData effect;
    effect.material = {101};
    effect.mesh = {102};
    ShapeModule shape;
    shape.mesh = {103};
    effect.modules.push_back(makeParticleModule(shape));
    ResourceReferences references;
    addEngineResourceReferences(references);
    const ReferenceFinder finder = references.find(ParticleEffectData::kResourceKind);
    REQUIRE(finder);
    std::vector<ResourceId> found;
    const ReferenceContext context{fixture.services.resources(), fixture.project->resources(), fixture.registry};
    finder(&effect, context, found);
    const std::set<ResourceId> ids(found.begin(), found.end());
    CHECK(ids.contains(101));
    CHECK(ids.contains(102));
    CHECK(ids.contains(103));
}

TEST_CASE("ParticleEmitter: the same seed gives the same particles")
{
    Fixture fixture;
    const ResourceId effect = fixture.effect("fire", randomEffect());
    ParticleEmitter& first = fixture.emitter(effect, kSeed, "First");
    ParticleEmitter& second = fixture.emitter(effect, kSeed, "Second");
    ParticleEmitter& other = fixture.emitter(effect, kSeed + 1, "Other");
    fixture.run(1.0f);

    REQUIRE(first.particleCount() > 0);
    CHECK(first.particles().positions == second.particles().positions);
    CHECK(first.particles().sizes == second.particles().sizes);
    CHECK(first.particles().positions != other.particles().positions);
}

TEST_CASE("ParticleEmitter: maxParticles is never exceeded")
{
    Fixture fixture;
    ParticleEffectData data;
    data.maxParticles = 50;
    EmissionModule emission;
    emission.rate = constantValue(10000.0f);
    data.modules.push_back(makeParticleModule(emission));
    ParticleEmitter& emitter = fixture.emitter(fixture.effect("flood", data));
    for (int i = 0; i < kFramesPerSecond; ++i) {
        fixture.scene.advance(kFrame);
        CHECK(emitter.particleCount() <= 50);
    }
    CHECK(emitter.particleCount() == 50);
    emitter.emit(10);
    CHECK(emitter.particleCount() == 50);
}

TEST_CASE("ParticleEmitter: a burst of 20 gives 20, repeats come at their interval")
{
    Fixture fixture;
    ParticleEmitter& single = fixture.emitter(fixture.effect("burst", burstEffect(20, 10.0f)), kSeed, "Single");
    ParticleEffectData repeated = burstEffect(5, 10.0f);
    EmissionModule emission;
    emission.rate = constantValue(0.0f);
    emission.bursts.push_back({.time = 0.0f, .count = 5, .cycles = 3, .interval = 0.25f});
    repeated.modules[0] = makeParticleModule(emission);
    ParticleEmitter& cycles = fixture.emitter(fixture.effect("cycles", repeated), kSeed, "Cycles");

    fixture.scene.advance(kFrame);
    CHECK(single.particleCount() == 20);
    CHECK(cycles.particleCount() == 5);
    fixture.run(0.3f);
    CHECK(single.particleCount() == 20);
    CHECK(cycles.particleCount() == 10);
    fixture.run(0.3f);
    CHECK(cycles.particleCount() == 15);
}

TEST_CASE("ParticleEmitter: a rate gives its count per second")
{
    Fixture fixture;
    ParticleEffectData data;
    EmissionModule emission;
    emission.rate = constantValue(30.0f);
    data.modules.push_back(makeParticleModule(emission));
    ParticleEmitter& emitter = fixture.emitter(fixture.effect("rate", data));
    fixture.run(2.0f);
    CHECK(emitter.particleCount() == doctest::Approx(60).epsilon(0.05));
}

TEST_CASE("ParticleEmitter: particles die after their lifetime, a finished effect is not alive")
{
    Fixture fixture;
    ParticleEmitter& emitter = fixture.emitter(fixture.effect("short", burstEffect(20, 0.5f)));
    fixture.run(0.25f);
    CHECK(emitter.particleCount() == 20);
    CHECK(emitter.isAlive());
    fixture.run(0.5f);
    CHECK(emitter.particleCount() == 0);
    fixture.run(0.5f);
    CHECK_FALSE(emitter.isPlaying());
    CHECK_FALSE(emitter.isAlive());
}

TEST_CASE("ParticleEmitter: world space keeps particles when the node moves, local moves them")
{
    Fixture fixture;
    ParticleEffectData worldData = burstEffect(1, 10.0f);
    ParticleEffectData localData = worldData;
    localData.space = ParticleSpace::Local;
    ParticleEmitter& world = fixture.emitter(fixture.effect("world", worldData), kSeed, "World");
    ParticleEmitter& local = fixture.emitter(fixture.effect("local", localData), kSeed, "Local");
    fixture.scene.advance(kFrame);
    REQUIRE(world.particleCount() == 1);
    REQUIRE(local.particleCount() == 1);
    const Vec3 worldStart = worldPosition(world, 0);
    const Vec3 localStart = worldPosition(local, 0);

    const Vec3 shift{10.0f, 0.0f, 0.0f};
    for (ParticleEmitter* emitter : {&world, &local}) {
        static_cast<Node3D*>(emitter->owner())->transform().setPosition(shift);
    }
    fixture.scene.updateTransforms();
    fixture.scene.advance(kFrame);
    CHECK(glm::length(worldPosition(world, 0) - worldStart) < 1e-4f);
    CHECK(glm::length(worldPosition(local, 0) - (localStart + shift)) < 1e-4f);
}

TEST_CASE("ParticleEmitter: a paused game moves nothing")
{
    Fixture fixture;
    ParticleEmitter& emitter = fixture.emitter(fixture.effect("rising", burstEffect(10, 10.0f, 2.0f)));
    fixture.scene.advance(kFrame);
    REQUIRE(emitter.particleCount() == 10);
    const std::vector<Vec3> before = emitter.particles().positions;
    const std::vector<float> ages = emitter.particles().ages;
    fixture.scene.time().setScale(0.0f);
    fixture.run(1.0f);
    CHECK(emitter.particles().positions == before);
    CHECK(emitter.particles().ages == ages);
    fixture.scene.time().setScale(1.0f);
    fixture.run(0.1f);
    CHECK(emitter.particles().positions != before);
}

TEST_CASE("ParticleEmitter: gravity pulls, drag slows, sizes and colours follow the lifetime")
{
    Fixture fixture;
    ParticleEffectData data = burstEffect(1, 10.0f);
    data.modules.push_back(makeParticleModule(GravityModule{}));
    SizeOverLifetimeModule grow;
    grow.curve = Curve{
        {{.time = 0.0f, .value = 1.0f, .tangent = CurveTangent::Linear},
         {.time = 1.0f, .value = 3.0f, .tangent = CurveTangent::Linear}}
    };
    data.modules.push_back(makeParticleModule(grow));
    ColorOverLifetimeModule fade;
    fade.gradient.alphas = {{.time = 0.0f, .alpha = 1.0f}, {.time = 1.0f, .alpha = 0.0f}};
    data.modules.push_back(makeParticleModule(fade));
    ParticleEmitter& emitter = fixture.emitter(fixture.effect("falling", data));
    fixture.run(1.0f);
    REQUIRE(emitter.particleCount() == 1);
    const float gravity = physicsSettingsOf(fixture.services).gravity().y;
    const float age = emitter.particles().ages[0];
    // Явный Эйлер отстаёт от g t^2 / 2 на шаг: сравнение с запасом.
    CHECK(emitter.particles().positions[0].y == doctest::Approx(0.5f * gravity * age * age).epsilon(0.05));
    CHECK(emitter.particles().sizes[0] == doctest::Approx(1.0f + 2.0f * age / 10.0f).epsilon(0.01));
    CHECK(emitter.particles().colors[0].a == doctest::Approx(1.0f - age / 10.0f).epsilon(0.01));

    ParticleEffectData dragged = burstEffect(1, 10.0f, 4.0f);
    dragged.modules.push_back(makeParticleModule(DragModule{.drag = 1.0f}));
    ParticleEmitter& slowed = fixture.emitter(fixture.effect("dragged", dragged), kSeed, "Slowed");
    fixture.run(1.0f);
    CHECK(glm::length(slowed.particles().velocities[0]) == doctest::Approx(4.0f * std::exp(-1.0f)).epsilon(0.05));
}

TEST_CASE("Particle wind: a resting particle catches up with the wind as 1 - e^-t, influence 0 holds it")
{
    constexpr float kWindSpeed = 5.0f;
    Fixture fixture;
    auto& zone = fixture.scene.root()->addChild<Node3D>("Wind").addComponent<WindZone>();
    zone.speed = kWindSpeed;
    zone.turbulence = 0.0f;
    zone.gustStrength = 0.0f;

    ParticleEffectData blown = burstEffect(1, 10.0f);
    blown.modules.push_back(makeParticleModule(WindModule{.influence = 1.0f}));
    ParticleEmitter& smoke = fixture.emitter(fixture.effect("blown", blown), kSeed, "Smoke");
    ParticleEffectData still = burstEffect(1, 10.0f);
    still.modules.push_back(makeParticleModule(WindModule{.influence = 0.0f}));
    ParticleEmitter& stone = fixture.emitter(fixture.effect("still", still), kSeed, "Stone");
    fixture.run(1.0f);
    REQUIRE(smoke.particleCount() == 1);
    REQUIRE(stone.particleCount() == 1);
    const float age = smoke.particles().ages[0];
    // Ветер дует вдоль -Z глобальной зоны.
    const Vec3 expected(0.0f, 0.0f, -kWindSpeed * (1.0f - std::exp(-age)));
    CHECK(glm::length(smoke.particles().velocities[0] - expected) < 0.05f);
    CHECK(stone.particles().velocities[0] == Vec3(0.0f));
}

namespace {

// Медленный шум: вокруг начала почти ровное поле, поэтому путь частицы
// мало зависит от длины шага.
const NoiseSettings kSlowNoise{.kind = NoiseKind::OpenSimplex2, .seed = 3, .frequency = 0.02f};

ParticleEffectData turbulentEffect(const NoiseModule& noise)
{
    ParticleEffectData data = burstEffect(1, 10.0f);
    data.modules.push_back(makeParticleModule(noise));

    return data;
}

// Положение единственной частицы после seconds при шаге 1 / framesPerSecond.
Vec3 positionAfter(Fixture& fixture, ParticleEmitter& emitter, float seconds, int framesPerSecond)
{
    const float step = 1.0f / static_cast<float>(framesPerSecond);
    for (int i = 0; i < static_cast<int>(seconds * static_cast<float>(framesPerSecond)); ++i) {
        fixture.scene.advance(step);
    }
    REQUIRE(emitter.particleCount() == 1);

    return emitter.particles().positions[0];
}

} // namespace

TEST_CASE("Particle noise: turbulence pushes by its strength, 0 holds, the path does not depend on the frame rate")
{
    Fixture fixture;
    const NoiseModule weak{.settings = kSlowNoise, .strength = constantValue(1.0f)};
    const NoiseModule strong{.settings = kSlowNoise, .strength = constantValue(2.0f)};
    const NoiseModule none{.settings = kSlowNoise, .strength = constantValue(0.0f)};
    ParticleEmitter& weakEmitter = fixture.emitter(fixture.effect("weak", turbulentEffect(weak)), kSeed, "Weak");
    ParticleEmitter& strongEmitter = fixture
                                         .emitter(fixture.effect("strong", turbulentEffect(strong)), kSeed, "Strong");
    ParticleEmitter& still = fixture.emitter(fixture.effect("none", turbulentEffect(none)), kSeed, "None");
    const Vec3 weakPath = positionAfter(fixture, weakEmitter, 0.5f, kFramesPerSecond);
    CHECK(glm::length(weakPath) > 0.05f);
    CHECK(glm::length(strongEmitter.particles().positions[0] - 2.0f * weakPath) < 0.05f * glm::length(weakPath));
    CHECK(still.particles().positions[0] == Vec3(0.0f));

    for (const int framesPerSecond : {20, 240}) {
        CAPTURE(framesPerSecond);
        Fixture other;
        ParticleEmitter& emitter = other.emitter(other.effect("weak", turbulentEffect(weak)));
        const Vec3 path = positionAfter(other, emitter, 0.5f, framesPerSecond);
        CHECK(glm::length(path - weakPath) < 0.1f * glm::length(weakPath));
    }
}

TEST_CASE("Particle noise: a shared noise acts like the same settings of its own, a missing one does nothing")
{
    Fixture fixture;
    REQUIRE(writeNoiseFile(fixture.directory / "wind.ynoise", kSlowNoise));
    const ResourceId shared = fixture.project->resources().add(fixture.directory / "wind.ynoise");
    REQUIRE(shared != 0);
    NoiseModule fromFile{.strength = constantValue(1.0f)};
    fromFile.noise.id = shared;
    NoiseModule missing = fromFile;
    missing.noise.id = shared + 1;
    const NoiseModule own{.settings = kSlowNoise, .strength = constantValue(1.0f)};
    ParticleEmitter& byFile = fixture.emitter(fixture.effect("file", turbulentEffect(fromFile)), kSeed, "File");
    ParticleEmitter& byOwn = fixture.emitter(fixture.effect("own", turbulentEffect(own)), kSeed, "Own");
    ParticleEmitter& byMissing = fixture.emitter(fixture.effect("missing", turbulentEffect(missing)), kSeed, "Missing");
    const Vec3 path = positionAfter(fixture, byOwn, 0.5f, kFramesPerSecond);

    CHECK(glm::length(path) > 0.05f);
    CHECK(byFile.particles().positions[0] == path);
    CHECK(byMissing.particles().positions[0] == Vec3(0.0f));
}

TEST_CASE("Particle noise: scroll moves the pattern, so a particle meets the field the scroll brings")
{
    Fixture fixture;
    const Vec3 scroll(3.0f, 0.0f, 0.0f);
    const NoiseModule flowing{.settings = kSlowNoise, .strength = constantValue(1.0f), .scroll = scroll};
    const NoiseModule standing{.settings = kSlowNoise, .strength = constantValue(1.0f)};
    ParticleEmitter& moving = fixture.emitter(fixture.effect("flowing", turbulentEffect(flowing)), kSeed, "Flowing");
    ParticleEmitter& fixed = fixture.emitter(fixture.effect("standing", turbulentEffect(standing)), kSeed, "Standing");
    positionAfter(fixture, moving, 2.0f, kFramesPerSecond);

    // Частицы почти не сдвинулись относительно узора, а узор ушёл на 6 м:
    // шум под ними другой, значит и путь другой.
    CHECK(glm::length(moving.particles().positions[0] - fixed.particles().positions[0]) > 0.05f);
}

TEST_CASE("ParticleEmitter: a disabled module does nothing, modules run in their own order")
{
    Fixture fixture;
    ParticleEffectData data = burstEffect(1, 10.0f);
    data.modules.push_back(makeParticleModule(GravityModule{}, false));
    ParticleEmitter& emitter = fixture.emitter(fixture.effect("off", data));
    fixture.run(0.5f);
    CHECK(emitter.particles().positions[0] == Vec3(0.0f));

    // Start в файле раньше Shape: всё равно и размер, и фигура применились.
    ParticleEffectData reordered = burstEffect(1, 10.0f);
    StartModule start;
    start.size = constantValue(2.0f);
    ShapeModule shape;
    shape.shape = ParticleShape::Edge;
    shape.radius = 5.0f;
    reordered.modules = {reordered.modules[0], makeParticleModule(start), makeParticleModule(shape)};
    ParticleEmitter& second = fixture.emitter(fixture.effect("reordered", reordered), kSeed, "Second");
    fixture.scene.advance(kFrame);
    CHECK(second.particles().sizes[0] == doctest::Approx(2.0f));
    CHECK(second.particles().positions[0].x != 0.0f);
}

TEST_CASE("ParticleEmitter: shapes put particles inside them")
{
    Fixture fixture;
    ParticleEffectData data = burstEffect(200, 10.0f);
    ShapeModule shape;
    shape.shape = ParticleShape::Sphere;
    shape.radius = 2.0f;
    data.modules.push_back(makeParticleModule(shape));
    ParticleEmitter& sphere = fixture.emitter(fixture.effect("sphere", data), kSeed, "Sphere");
    shape.shape = ParticleShape::Box;
    shape.boxSize = {1.0f, 2.0f, 3.0f};
    data.modules.back() = makeParticleModule(shape);
    ParticleEmitter& box = fixture.emitter(fixture.effect("box", data), kSeed, "Box");
    fixture.scene.advance(kFrame);
    for (const Vec3& position : sphere.particles().positions) {
        CHECK(glm::length(position) <= 2.0f + 1e-4f);
    }
    for (const Vec3& position : box.particles().positions) {
        CHECK(glm::all(glm::lessThanEqual(glm::abs(position), Vec3(0.5f, 1.0f, 1.5f) + 1e-4f)));
    }
}

TEST_CASE("ParticleEmitter: prewarm starts a looping effect already full, emit and scripts work")
{
    Fixture fixture;
    ParticleEffectData data;
    data.duration = 1.0f;
    EmissionModule emission;
    emission.rate = constantValue(20.0f);
    StartModule start;
    start.lifetime = constantValue(1.0f);
    data.modules = {makeParticleModule(emission), makeParticleModule(start)};
    const ResourceId id = fixture.effect("loop", data);
    ParticleEmitter& warm = fixture.emitter(id, kSeed, "Warm");
    warm.setPrewarm(true);
    ParticleEmitter& cold = fixture.emitter(id, kSeed, "Cold");
    fixture.scene.advance(kFrame);
    CHECK(warm.particleCount() >= 18);
    CHECK(cold.particleCount() <= 1);

    ParticleEmitter& quiet = fixture.emitter(fixture.effect("quiet", quietEffect()), kSeed, "Quiet");
    quiet.setPlayOnStart(false);
    fixture.scene.advance(kFrame);
    CHECK_FALSE(quiet.isPlaying());
    const std::vector<PropertyValue> count{PropertyValue(7)};
    REQUIRE(callMethod(quiet, "emit", count, fixture.registry).called);
    CHECK(quiet.particleCount() == 7);
    REQUIRE(callMethod(quiet, "clear", {}, fixture.registry).called);
    CHECK(quiet.particleCount() == 0);
    REQUIRE(callMethod(quiet, "play", {}, fixture.registry).called);
    CHECK(quiet.isPlaying());
}

TEST_CASE("ParticleEmitter: Extract gives a frame item with its particles and the effect's material")
{
    Fixture fixture;
    ParticleEffectData data = burstEffect(5, 10.0f);
    data.material = {builtin::kAdditiveParticleMaterial};
    data.render = ParticleRender::StretchedBillboard;
    ParticleEmitter& emitter = fixture.emitter(fixture.effect("sparks", data));
    fixture.scene.advance(kFrame);
    REQUIRE(emitter.particleCount() == 5);

    FrameData frame;
    FrameMaterials materials(fixture.services.resources(), frame);
    extractParticles(fixture.scene, materials, frame);
    REQUIRE(frame.particles.size() == 1);
    const ParticleDrawItem& item = frame.particles.front();
    CHECK(item.instanceCount == 5);
    CHECK(frame.particleInstances.size() == 5);
    CHECK(item.render == ParticleRender::StretchedBillboard);
    CHECK(frame.materials[item.material].id == builtin::kAdditiveParticleMaterial);
    CHECK(item.overrides == DrawItem::kNoOverrides);

    emitter.setEnabled(false);
    FrameData off;
    FrameMaterials offMaterials(fixture.services.resources(), off);
    extractParticles(fixture.scene, offMaterials, off);
    CHECK(off.particles.empty());
}

TEST_CASE("ParticleEmitter: the texture of an effect replaces the picture of its material")
{
    Fixture fixture;
    ParticleEffectData data = burstEffect(1, 10.0f);
    data.texture = {builtin::kGrid1mTexture};
    fixture.emitter(fixture.effect("leaves", data));
    fixture.scene.advance(kFrame);

    FrameData frame;
    FrameMaterials materials(fixture.services.resources(), frame);
    extractParticles(fixture.scene, materials, frame);
    REQUIRE(frame.particles.size() == 1);
    const ParticleDrawItem& item = frame.particles.front();
    CHECK(frame.materials[item.material].id == builtin::kDefaultParticleMaterial);
    REQUIRE(item.overrides < frame.overrides.size());
    const auto textures = frame.overrides[item.overrides].textures;
    CHECK(std::ranges::any_of(textures, [](const FrameTexture& texture) {
        return texture.id == builtin::kGrid1mTexture;
    }));
}

TEST_CASE("Particle materials: the built-in ones draw the default particle, a white soft circle")
{
    ResourceCache cache;
    const TextureData* picture = cache.find<TextureData>(builtin::kDefaultParticleTexture);
    REQUIRE(picture);
    const auto alphaAt = [&](int x, int y) {
        return int(picture->pixels[static_cast<std::size_t>((y * picture->width + x) * kRgbaChannels + kAlphaChannel)]);
    };
    const int middle = picture->width / 2;
    CHECK(alphaAt(middle, middle) > 250);
    CHECK(alphaAt(middle + picture->width / 4, middle) > 50);
    CHECK(alphaAt(middle + picture->width / 4, middle) < 250);
    CHECK(alphaAt(0, 0) == 0);
    for (const ResourceId id :
         {builtin::kDefaultParticleMaterial, builtin::kAdditiveParticleMaterial, builtin::kLitParticleMaterial}) {
        const MaterialData* material = cache.find<MaterialData>(id);
        REQUIRE(material);
        CHECK(material->textures.at(std::string(kParticleTextureSlot)) == builtin::kDefaultParticleTexture);
    }
}

namespace {

// Одна частица в начале координат без скорости, падает под тяготением.
ParticleEffectData fallingEffect(const CollisionModule& collision, float lifetime = 10.0f)
{
    ParticleEffectData data = burstEffect(1, lifetime);
    StartModule start;
    start.lifetime = constantValue(lifetime);
    start.speed = constantValue(0.0f);
    start.size = constantValue(0.2f);
    data.modules[1] = makeParticleModule(start);
    data.modules.push_back(makeParticleModule(GravityModule{}));
    data.modules.push_back(makeParticleModule(collision));

    return data;
}

CollisionModule floorAt(float height, ParticleCollisionMode mode)
{
    CollisionModule collision;
    collision.mode = mode;
    collision.planes = {{.point = Vec3(0.0f, height, 0.0f)}};

    return collision;
}

} // namespace

TEST_CASE("Particle collision: a particle bounces on a plane and never goes through it")
{
    Fixture fixture;
    ParticleEmitter& emitter = fixture.emitter(
        fixture.effect("bouncy", fallingEffect(floorAt(-1.0f, ParticleCollisionMode::Planes)))
    );
    float lowest = 0.0f;
    bool rose = false;
    for (int i = 0; i < 2 * kFramesPerSecond; ++i) {
        fixture.scene.advance(kFrame);
        if (emitter.particleCount() == 1) {
            lowest = std::min(lowest, emitter.particles().positions[0].y);
            rose = rose || emitter.particles().velocities[0].y > 0.0f;
        }
    }
    // Радиус частицы - половина размера 0.2.
    CHECK(lowest >= -1.0f + 0.1f - 1e-3f);
    CHECK(rose);
}

TEST_CASE("Particle collision: a lifetime loss of 1 kills a particle at its hit, the world's colliders are hit too")
{
    Fixture fixture;
    CollisionModule deadly = floorAt(-1.0f, ParticleCollisionMode::Planes);
    deadly.lifetimeLoss = 1.0f;
    ParticleEmitter& drop = fixture.emitter(fixture.effect("drop", fallingEffect(deadly)), kSeed, "Drop");

    auto& floor = fixture.scene.root()->addChild<Node3D>("Floor");
    floor.transform().setPosition({0.0f, -2.5f, 0.0f});
    floor.addComponent<BoxCollider>().setSize({20.0f, 1.0f, 20.0f});
    ParticleEmitter& ball = fixture.emitter(
        fixture.effect("ball", fallingEffect(floorAt(0.0f, ParticleCollisionMode::World))),
        kSeed,
        "Ball"
    );
    float lowest = 0.0f;
    for (int i = 0; i < 3 * kFramesPerSecond; ++i) {
        fixture.scene.advance(kFrame);
        if (ball.particleCount() == 1) {
            lowest = std::min(lowest, ball.particles().positions[0].y);
        }
    }
    CHECK(drop.particleCount() == 0);
    REQUIRE(ball.particleCount() == 1);
    // Верх коробки - на -2, радиус частицы 0.1.
    CHECK(lowest >= -2.0f + 0.1f - 0.02f);
    CHECK(lowest < -1.5f);
}

TEST_CASE(
    "Particle collision: a hit leaves a decal at the hit point with the surface's normal, at most so many a second"
)
{
    Fixture fixture;
    REQUIRE(writeMaterialFile(fixture.directory / "drop.ymat", {.shader = builtin::kDecalShader}));
    const ResourceId drop = fixture.project->resources().add("drop.ymat");
    CollisionModule marking = floorAt(-1.0f, ParticleCollisionMode::Planes);
    marking.lifetimeLoss = 1.0f;
    marking.decal = {drop};
    marking.decalSize = 0.3f;
    fixture.emitter(fixture.effect("mark", fallingEffect(marking)), kSeed, "Mark");
    fixture.run(1.5f);
    DecalSystem* decals = fixture.scene.system<DecalSystem>();
    REQUIRE(decals);
    REQUIRE(decals->count() == 1);
    // Коробка декали: середина - в точке удара на плоскости, своя +Z - нормаль
    // плоскости, сторона - decalSize.
    const Mat4& box = decals->pooled().front().box;
    CHECK(glm::length(Vec3(box[3]) - Vec3(0.0f, -1.0f, 0.0f)) < 1e-3f);
    CHECK(glm::dot(glm::normalize(Vec3(box[2])), Vec3(0.0f, 1.0f, 0.0f)) == doctest::Approx(1.0f));
    CHECK(glm::length(Vec3(box[0])) == doctest::Approx(0.3f));

    // Ливень из 30 капель за раз в одну точку - не больше пяти следов в
    // секунду (без замены соседних следов).
    decals->clear();
    constexpr int kDrops = 30;
    constexpr float kPerSecond = 5.0f;
    ParticleEffectData rain = fallingEffect(marking);
    rain.modules[0] = makeParticleModule(
        EmissionModule{.rate = constantValue(0.0f), .bursts = {{.time = 0.0f, .count = kDrops}}}
    );
    marking.decalsPerSecond = kPerSecond;
    marking.decalReplaceShare = 0.0f;
    rain.modules.back() = makeParticleModule(marking);
    fixture.emitter(fixture.effect("rain", rain), kSeed, "Rain");
    fixture.run(1.5f);
    CHECK(decals->count() == static_cast<std::size_t>(kPerSecond));

    // С заменой соседних следов новый ложится вместо прежнего.
    decals->clear();
    marking.decalReplaceShare = kDefaultDecalReplaceShare;
    rain.modules.back() = makeParticleModule(marking);
    fixture.emitter(fixture.effect("rain replacing", rain), kSeed, "Rain Replacing");
    fixture.run(1.5f);
    CHECK(decals->count() == 1);
}

TEST_CASE("Particle shapes: the Spline shape lays particles on the curve of the spline on the emitter's node")
{
    Fixture fixture;
    ParticleEffectData effect = burstEffect(50, 10.0f);
    ShapeModule shape;
    shape.shape = ParticleShape::Spline;
    effect.modules.push_back(makeParticleModule(shape));
    ParticleEmitter& emitter = fixture.emitter(fixture.effect("along", effect));
    auto& node = static_cast<Node3D&>(*emitter.owner());
    node.transform().setPosition({2.0f, 1.0f, -3.0f});
    auto& spline = node.addComponent<Spline>();
    spline.setPoints({
        {.position = {0.0f, 0.0f, 0.0f}},
        {.position = {4.0f, 0.0f, -3.0f}},
        {.position = {8.0f, 2.0f, 1.0f}},
    });
    fixture.scene.updateTransforms();
    fixture.scene.advance(kFrame);
    REQUIRE(emitter.particleCount() == 50);
    float farthest = 0.0f;
    float spread = 0.0f;
    for (std::size_t i = 0; i < emitter.particleCount(); ++i) {
        // Частицы эффекта в пространстве мира: положения уже мировые.
        const Vec3& at = emitter.particles().positions[i];
        const float distance = spline.nearestDistance(at);
        farthest = std::max(farthest, glm::length(spline.pointAt(distance) - at));
        spread = std::max(spread, distance);
    }
    CHECK(farthest < 1e-2f);
    // Частицы - по всей длине, а не в одной точке.
    CHECK(spread > spline.length() * 0.8f);
}

TEST_CASE("Sub emitters: particles of another effect are born at birth, death and hits, and are drawn")
{
    Fixture fixture;
    ParticleEffectData sparks = burstEffect(0, 10.0f);
    const ResourceId sparksId = fixture.effect("sparks", sparks);

    ParticleEffectData dying = burstEffect(3, 0.1f);
    SubEmitterModule onDeath;
    onDeath.effect = {sparksId};
    onDeath.count = 4;
    dying.modules.push_back(makeParticleModule(onDeath));
    ParticleEmitter& fireworks = fixture.emitter(fixture.effect("fireworks", dying), kSeed, "Fireworks");

    ParticleEffectData born = burstEffect(5, 10.0f);
    SubEmitterModule onBirth = onDeath;
    onBirth.event = ParticleSubEvent::Birth;
    onBirth.count = 2;
    born.modules.push_back(makeParticleModule(onBirth));
    ParticleEmitter& trail = fixture.emitter(fixture.effect("trail", born), kSeed, "Trail");

    CollisionModule deadly = floorAt(-1.0f, ParticleCollisionMode::Planes);
    deadly.lifetimeLoss = 1.0f;
    ParticleEffectData rain = fallingEffect(deadly);
    SubEmitterModule onHit = onDeath;
    onHit.event = ParticleSubEvent::Collision;
    onHit.count = 3;
    rain.modules.push_back(makeParticleModule(onHit));
    ParticleEmitter& drop = fixture.emitter(fixture.effect("rain", rain), kSeed, "Drop");

    fixture.run(1.0f);
    const auto subCount = [](const ParticleEmitter& emitter) {
        std::size_t count = 0;
        for (const auto& sub : emitter.subParticles()) {
            count += sub.simulation->particles().size();
        }

        return count;
    };
    CHECK(fireworks.particleCount() == 0);
    CHECK(subCount(fireworks) == 12);
    CHECK(fireworks.isAlive());
    CHECK(subCount(trail) == 10);
    CHECK(drop.particleCount() == 0);
    CHECK(subCount(drop) == 3);

    FrameData frame;
    FrameMaterials materials(fixture.services.resources(), frame);
    extractParticles(fixture.scene, materials, frame);
    // Фейерверк: только искры; след: свои и вложенные; капля: только брызги.
    CHECK(frame.particles.size() == 4);
    CHECK(frame.particleInstances.size() == 12 + 5 + 10 + 3);
}
