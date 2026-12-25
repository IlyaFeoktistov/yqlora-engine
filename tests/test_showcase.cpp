// Пример examples/showcase: проект со всем, что умеет движок, - меню,
// деревня, мастерская и пещера с переходами между ними. Его сцены и
// ресурсы пишет генератор ниже (тест "Showcase: regenerate", по умолчанию
// пропущен: запускается руками, когда движок меняется так, что пример надо
// пересобрать), а остальные тесты открывают готовый пример со скриптами
// витрины (showcase/scripts, собираются вместе с движком) и играют его,
// поэтому изменение, которое ломает пример, видно сразу. Картинку пламени и
// сетку пруда рисует tools/showcase_assets.py.

#ifdef YQLORA_SHOWCASE_MODULE

#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/blockout/BlockoutShape.hpp>
#include <yqlora/camera/CameraDirector.hpp>
#include <yqlora/camera/FirstPersonCamera.hpp>
#include <yqlora/camera/FollowCamera.hpp>
#include <yqlora/camera/StaticCamera.hpp>
#include <yqlora/camera/ThirdPersonCamera.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/JsonFile.hpp>
#include <yqlora/core/JsonId.hpp>
#include <yqlora/editor/BodyChainBuilder.hpp>
#include <yqlora/editor/ChainBuilder.hpp>
#include <yqlora/editor/NewScene.hpp>
#include <yqlora/gameplay/Checkpoint.hpp>
#include <yqlora/gameplay/DamageZone.hpp>
#include <yqlora/gameplay/Health.hpp>
#include <yqlora/gameplay/Interactable.hpp>
#include <yqlora/gameplay/Interactor.hpp>
#include <yqlora/gameplay/KillZone.hpp>
#include <yqlora/gameplay/Oscillator.hpp>
#include <yqlora/gameplay/PathMover.hpp>
#include <yqlora/gameplay/Pickup.hpp>
#include <yqlora/gameplay/PlayerController.hpp>
#include <yqlora/gameplay/Respawner.hpp>
#include <yqlora/gameplay/Rotator.hpp>
#include <yqlora/i18n/Translation.hpp>
#include <yqlora/i18n/TranslationFile.hpp>
#include <yqlora/import/ImportLoaders.hpp>
#include <yqlora/import/PackageBuild.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputContext.hpp>
#include <yqlora/material/MaterialData.hpp>
#include <yqlora/material/MaterialFile.hpp>
#include <yqlora/particles/ParticleEffectFile.hpp>
#include <yqlora/particles/ParticleEmitter.hpp>
#include <yqlora/particles/ParticleModules.hpp>
#include <yqlora/particles/ParticleSimulation.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/CapsuleCollider.hpp>
#include <yqlora/physics/CharacterController.hpp>
#include <yqlora/physics/ConvexCollider.hpp>
#include <yqlora/physics/CylinderCollider.hpp>
#include <yqlora/physics/Joint.hpp>
#include <yqlora/physics/MeshCollider.hpp>
#include <yqlora/physics/PhysicsChain.hpp>
#include <yqlora/physics/PhysicsMaterialFile.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/physics/SphereCollider.hpp>
#include <yqlora/platform/Platform.hpp>
#include <yqlora/platform/Window.hpp>
#include <yqlora/project/BuildSettings.hpp>
#include <yqlora/project/GeneralSettings.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/reflection/ObjectAccess.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/render/DirectionalLight3D.hpp>
#include <yqlora/render/FrameBuilder.hpp>
#include <yqlora/render/GraphicsBackend.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/render/PointLight3D.hpp>
#include <yqlora/render/Renderer.hpp>
#include <yqlora/render/SpotLight3D.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/resource/ResourceDatabase.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Prefab.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneRequests.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/scripting/GameModule.hpp>
#include <yqlora/ui/BoxContainer.hpp>
#include <yqlora/ui/Button.hpp>
#include <yqlora/ui/Center.hpp>
#include <yqlora/ui/InteractionPrompt.hpp>
#include <yqlora/ui/Label.hpp>
#include <yqlora/ui/MenuActions.hpp>
#include <yqlora/ui/Panel.hpp>
#include <yqlora/ui/ProgressBar.hpp>
#include <yqlora/ui/UiCanvas.hpp>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <stb_image_write.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

using namespace yqlora;
namespace fs = std::filesystem;

namespace {

const fs::path kShowcase = YQLORA_SHOWCASE_DIR;
constexpr const char* kMenuScene = "scenes/Menu.yscene";
constexpr const char* kVillageScene = "scenes/Village.yscene";
constexpr const char* kWorkshopScene = "scenes/Workshop.yscene";
constexpr const char* kCaveScene = "scenes/Cave.yscene";
constexpr const char* kPlayerGroup = "player";
constexpr float kFrame = 1.0f / 60.0f;
constexpr int kFramesPerSecond = 60;
// EV100 пещеры: пасмурный вечер, при котором виден свет факела (автоэкспозиция
// придёт с постобработкой).
constexpr float kCaveExposure = 12.0f;
// Приоритет рига, который в эфире с начала сцены.
constexpr int kDefaultRigPriority = 1;

// Тексты витрины: ключ, английский, русский. Ключи menu.* - тексты шаблона
// меню паузы, их переводит сама игра.
struct Text {
    const char* key;
    const char* en;
    const char* ru;
};

constexpr Text kTexts[] = {
    {"showcase.title", "Yqlora Showcase", "Витрина Yqlora"},
    {"showcase.play", "Play", "Играть"},
    {"showcase.quit", "Quit", "Выход"},
    {"showcase.coins", "Coins:", "Монетки:"},
    {"showcase.hint.controls",
     "WASD - walk, mouse - look, wheel - zoom, Space - jump, Shift - run, E - use, Esc - pause",
     "WASD - ходить, мышь - смотреть, колесо - приблизить, Пробел - прыжок, Shift - бег, E - действие, Esc - пауза"},
    {"showcase.hint.coins", "Collect the coins: walk into them", "Соберите монетки: просто пройдите через них"},
    {"showcase.hint.fire",
     "A campfire: flames, lit smoke and embers, warm light",
     "Костёр: пламя, освещённый дым и искры, тёплый свет"},
    {"showcase.hint.lava", "Lava burns! Watch your health top left", "Лава жжётся! Здоровье - слева вверху"},
    {"showcase.hint.platform",
     "Stand on the green platform - it lifts you",
     "Встаньте на зелёную платформу - она поднимет"},
    {"showcase.hint.firstPerson", "Inside the hut the view is first person", "В хижине вид от первого лица"},
    {"showcase.hint.topDown", "In the yard the camera looks from above", "Во дворе камера смотрит сверху"},
    {"showcase.hint.portal", "The portal leads to the cave", "Портал ведёт в пещеру"},
    {"showcase.hint.workshop",
     "The workshop: ropes, joints, ice and bounce",
     "Мастерская: верёвки, скрепления, лёд и прыгучесть"},
    {"showcase.hint.rope",
     "A rope of bodies on joints: push the lantern",
     "Верёвка из тел на скреплениях: толкните фонарь"},
    {"showcase.hint.gate", "The gate swings on a hinge: walk into it", "Калитка на петле: толкните её"},
    {"showcase.hint.spring", "A crate on a spring", "Ящик на пружине"},
    {"showcase.hint.ice", "Ice: the crate slides, so do you", "Лёд: ящик скользит, и вы тоже"},
    {"showcase.hint.balls", "Bouncy balls of a bouncy physics material", "Мячи из прыгучего физического материала"},
    {"showcase.hint.cave",
     "Rain splashes on the rocks; the pond has waves",
     "Дождь разбивается о камни, у пруда волны"},
    {"showcase.hint.back", "The portal back to the village", "Портал обратно в деревню"},
    {"showcase.hint.carry",
     "Crates and barrels: E - pick up and put down, left mouse button - throw",
     "Ящики и бочки: E - поднять и отпустить, левая кнопка мыши - бросить"},
    {"showcase.hint.chain",
     "A chain bridge: links on swing and twist joints, fixed at both ends",
     "Цепной мост: звенья на скреплениях с качанием и кручением, концы закреплены"},
    {"showcase.hint.lever", "Pull the lever (E): the gate slides up", "Потяните рычаг (E): решётка поедет вверх"},
    {"showcase.hint.lamp",
     "A lamp on a cone joint: it swings within a cone",
     "Лампа на конусном скреплении: качается в пределах конуса"},
    {"showcase.hint.turnstile", "A turnstile on a hinge with a motor", "Вертушка на петле с мотором"},
    {"showcase.hint.tower",
     "Glued crates: fixed joints that break under a hit - throw a crate",
     "Склеенные ящики: скрепления ломаются от удара - бросьте ящик"},
    {"showcase.hint.snake",
     "A snake: a body chain bent by muscles crawls by grip",
     "Змея: цепь тел, которую гнут мышцы, ползёт за счёт сцепления"},
    {"showcase.hint.shapes",
     "Barrels are cylinder colliders, the rock is a convex one",
     "У бочек цилиндрические коллайдеры, у камня - выпуклый"},
    {"showcase.prompt.pickUp", "Pick up", "Поднять"},
    {"showcase.prompt.lever", "Pull the lever", "Потянуть рычаг"},
    {"menu.paused", "Paused", "Пауза"},
    {"menu.resume", "Resume", "Продолжить"},
    {"menu.settings", "Settings", "Настройки"},
    {"menu.mainMenu", "Main menu", "Главное меню"},
    {"menu.quit", "Quit", "Выход"},
    {"menu.play", "Play", "Играть"},
    {"menu.resolution", "Resolution", "Разрешение"},
    {"menu.windowMode", "Window mode", "Режим окна"},
    {"menu.vsync", "Vertical sync", "Вертикальная синхронизация"},
    {"menu.shadows", "Shadows", "Тени"},
    {"menu.shadowQuality", "Shadow quality", "Качество теней"},
    {"menu.renderScale", "Render scale", "Масштаб рендера"},
    {"menu.language", "Language", "Язык"},
    {"menu.controls", "Controls", "Управление"},
    {"menu.reset", "Reset", "Сбросить"},
    {"menu.back", "Back", "Назад"},
};

// --- Генератор ---------------------------------------------------------

// Всё, на что ссылаются сцены.
struct Assets {
    ResourceId menu = 0;
    ResourceId village = 0;
    ResourceId workshop = 0;
    ResourceId cave = 0;
    ResourceId flames = 0;
    ResourceId smoke = 0;
    ResourceId embers = 0;
    ResourceId rain = 0;
    ResourceId portalSparks = 0;
    ResourceId playerMaterial = 0;
    ResourceId coinMaterial = 0;
    ResourceId crateMaterial = 0;
    ResourceId waterMaterial = 0;
    ResourceId flameMaterial = 0;
    ResourceId ice = 0;
    ResourceId bouncy = 0;
    ResourceId crate = 0;
    ResourceId pauseMenu = 0;
    ResourceId pondMesh = 0;
};

struct Generator {
    const TypeRegistry& registry;
    EngineServices& services;
    Project& project;
    Assets assets;

    ResourceId add(const fs::path& file) const
    {
        const ResourceId id = project.resources().add(kShowcase / file);
        REQUIRE(id != 0);

        return id;
    }

    // Компонент скрипта витрины по имени типа, с полями fields.
    Component& script(Node& node, std::string_view type, const std::map<std::string, PropertyValue>& fields = {}) const
    {
        const TypeInfo* info = registry.find(type);
        REQUIRE(info);
        Component& component = node.addComponent(info->createComponent());
        for (const auto& [name, value] : fields) {
            REQUIRE(setProperty(component, name, value, registry));
        }

        return component;
    }
};

Curve line(float from, float to)
{
    return Curve{
        {{.time = 0.0f, .value = from, .tangent = CurveTangent::Linear},
         {.time = 1.0f, .value = to, .tangent = CurveTangent::Linear}}
    };
}

// Реалистичное пламя: языки из листа кадров, от белого ядра через жёлтое и
// оранжевое к тёмно-красному, с вращением и сужением к концу жизни.
ParticleEffectData flames(ResourceId material)
{
    ParticleEffectData effect;
    effect.material = {material};
    EmissionModule emission;
    emission.rate = constantValue(40.0f);
    ShapeModule shape;
    shape.radius = 0.3f;
    shape.angle = 6.0f;
    StartModule start;
    start.lifetime = rangeValue(0.5f, 0.9f);
    start.speed = rangeValue(0.8f, 1.6f);
    start.size = rangeValue(0.5f, 0.9f);
    start.rotation = rangeValue(-15.0f, 15.0f);
    ColorOverLifetimeModule color;
    color.gradient.colors = {
        {.time = 0.0f, .color = {1.0f, 0.95f, 0.8f}},
        {.time = 0.25f, .color = {1.0f, 0.75f, 0.25f}},
        {.time = 0.6f, .color = {0.95f, 0.35f, 0.05f}},
        {.time = 1.0f, .color = {0.4f, 0.05f, 0.02f}},
    };
    color.gradient.alphas = {
        {.time = 0.0f, .alpha = 0.0f},
        {.time = 0.12f, .alpha = 1.0f},
        {.time = 1.0f, .alpha = 0.0f},
    };
    SizeOverLifetimeModule size;
    size.curve = Curve{{{.time = 0.0f, .value = 0.6f}, {.time = 0.3f, .value = 1.0f}, {.time = 1.0f, .value = 0.35f}}};
    RotationOverLifetimeModule spin;
    spin.speed = rangeValue(-40.0f, 40.0f);
    SpriteSheetModule sheet;
    sheet.columns = 4;
    sheet.rows = 4;
    effect.modules = {
        makeParticleModule(emission),
        makeParticleModule(shape),
        makeParticleModule(start),
        makeParticleModule(GravityModule{.scale = -0.15f}),
        makeParticleModule(color),
        makeParticleModule(size),
        makeParticleModule(spin),
        makeParticleModule(sheet),
    };

    return effect;
}

ParticleEffectData smoke()
{
    ParticleEffectData effect;
    effect.material = {builtin::kLitParticleMaterial};
    EmissionModule emission;
    emission.rate = constantValue(10.0f);
    ShapeModule shape;
    shape.radius = 0.3f;
    shape.angle = 8.0f;
    StartModule start;
    start.lifetime = rangeValue(3.0f, 5.0f);
    start.speed = rangeValue(0.4f, 0.7f);
    start.size = rangeValue(0.6f, 1.1f);
    start.rotation = rangeValue(0.0f, 360.0f);
    start.color.color = {0.35f, 0.34f, 0.33f, 0.45f};
    VelocityOverLifetimeModule drift;
    drift.x = rangeValue(-0.3f, 0.3f);
    drift.z = rangeValue(-0.2f, 0.2f);
    ColorOverLifetimeModule color;
    color.gradient.alphas = {
        {.time = 0.0f, .alpha = 0.0f},
        {.time = 0.15f, .alpha = 1.0f},
        {.time = 1.0f, .alpha = 0.0f},
    };
    SizeOverLifetimeModule size;
    size.curve = line(0.6f, 2.5f);
    RotationOverLifetimeModule spin;
    spin.speed = rangeValue(-15.0f, 15.0f);
    effect.modules = {
        makeParticleModule(emission),
        makeParticleModule(shape),
        makeParticleModule(start),
        makeParticleModule(GravityModule{.scale = -0.04f}),
        makeParticleModule(DragModule{.drag = 0.4f}),
        makeParticleModule(drift),
        makeParticleModule(color),
        makeParticleModule(size),
        makeParticleModule(spin),
    };

    return effect;
}

ParticleEffectData embers()
{
    ParticleEffectData effect;
    effect.material = {builtin::kAdditiveParticleMaterial};
    effect.render = ParticleRender::StretchedBillboard;
    effect.stretch = 0.04f;
    EmissionModule emission;
    emission.rate = constantValue(8.0f);
    ShapeModule shape;
    shape.radius = 0.25f;
    shape.angle = 25.0f;
    StartModule start;
    start.lifetime = rangeValue(1.0f, 2.2f);
    start.speed = rangeValue(1.5f, 3.5f);
    start.size = constantValue(0.03f);
    start.color.color = {1.0f, 0.55f, 0.15f, 1.0f};
    VelocityOverLifetimeModule drift;
    drift.x = rangeValue(-0.6f, 0.6f);
    ColorOverLifetimeModule color;
    color.gradient.alphas = {{.time = 0.0f, .alpha = 1.0f}, {.time = 1.0f, .alpha = 0.0f}};
    effect.modules = {
        makeParticleModule(emission),
        makeParticleModule(shape),
        makeParticleModule(start),
        makeParticleModule(GravityModule{.scale = 0.25f}),
        makeParticleModule(DragModule{.drag = 0.8f}),
        makeParticleModule(drift),
        makeParticleModule(color),
    };

    return effect;
}

// Вихрь портала: искры по кругу арки летят внутрь и гаснут. Круг лежит в
// плоскости XZ узла; узел повёрнут так, чтобы круг стоял в проёме.
ParticleEffectData portalSparks()
{
    ParticleEffectData effect;
    effect.material = {builtin::kAdditiveParticleMaterial};
    effect.space = ParticleSpace::Local;
    EmissionModule emission;
    emission.rate = constantValue(80.0f);
    ShapeModule shape;
    shape.shape = ParticleShape::Circle;
    shape.radius = 1.1f;
    shape.radiusThickness = 0.2f;
    StartModule start;
    start.lifetime = rangeValue(0.8f, 1.6f);
    start.speed = rangeValue(-0.6f, -0.2f);
    start.size = rangeValue(0.05f, 0.15f);
    start.color.mode = ParticleColorMode::Range;
    start.color.color = {0.5f, 0.3f, 1.0f, 1.0f};
    start.color.colorMax = {0.2f, 0.8f, 1.0f, 1.0f};
    ColorOverLifetimeModule fade;
    fade.gradient.alphas = {
        {.time = 0.0f, .alpha = 0.0f},
        {.time = 0.2f, .alpha = 1.0f},
        {.time = 1.0f, .alpha = 0.0f},
    };
    effect.modules = {
        makeParticleModule(emission),
        makeParticleModule(shape),
        makeParticleModule(start),
        makeParticleModule(fade),
    };

    return effect;
}

ParticleEffectData splash()
{
    ParticleEffectData effect;
    effect.loop = false;
    EmissionModule emission;
    emission.rate = constantValue(0.0f);
    ShapeModule shape;
    shape.shape = ParticleShape::Hemisphere;
    shape.radius = 0.05f;
    StartModule start;
    start.lifetime = rangeValue(0.2f, 0.35f);
    start.speed = rangeValue(0.8f, 1.5f);
    start.size = constantValue(0.03f);
    start.color.color = {0.7f, 0.8f, 0.9f, 0.6f};
    effect.modules = {
        makeParticleModule(emission),
        makeParticleModule(shape),
        makeParticleModule(start),
        makeParticleModule(GravityModule{}),
    };

    return effect;
}

ParticleEffectData rain(ResourceId splashEffect)
{
    ParticleEffectData effect;
    effect.render = ParticleRender::StretchedBillboard;
    effect.stretch = 0.03f;
    effect.maxParticles = 3000;
    EmissionModule emission;
    emission.rate = constantValue(600.0f);
    ShapeModule shape;
    shape.shape = ParticleShape::Box;
    shape.boxSize = {30.0f, 0.1f, 30.0f};
    StartModule start;
    start.lifetime = constantValue(3.0f);
    start.speed = constantValue(0.0f);
    start.size = constantValue(0.02f);
    start.color.color = {0.7f, 0.75f, 0.85f, 0.5f};
    CollisionModule collision;
    collision.lifetimeLoss = 1.0f;
    SubEmitterModule splashes;
    splashes.effect = {splashEffect};
    splashes.event = ParticleSubEvent::Collision;
    splashes.count = 3;
    effect.modules = {
        makeParticleModule(emission),
        makeParticleModule(shape),
        makeParticleModule(start),
        makeParticleModule(GravityModule{.scale = 2.0f}),
        makeParticleModule(collision),
        makeParticleModule(splashes),
    };

    return effect;
}

template <typename T = Node3D>
T& at(Node& parent, const std::string& name, const Vec3& position)
{
    auto& node = parent.addChild<T>(name);
    node.transform().setPosition(position);

    return node;
}

// Блок блокаута с материалом и коллайдером по своему мешу.
Node3D& block(
    Node& parent,
    const std::string& name,
    BlockoutKind kind,
    const Vec3& size,
    const Vec3& position,
    ResourceId material
)
{
    Node3D& node = at(parent, name, position);
    node.addComponent<MeshRenderer>().setMaterials({{material}});
    auto& shape = node.addComponent<BlockoutShape>();
    shape.setKind(kind);
    shape.setSize(size);
    node.addComponent<MeshCollider>().setSource(MeshSource::Renderer);

    return node;
}

Node3D& meshNode(Node& parent, const std::string& name, ResourceId mesh, ResourceId material, const Vec3& position)
{
    Node3D& node = at(parent, name, position);
    auto& renderer = node.addComponent<MeshRenderer>();
    renderer.setMesh({mesh});
    renderer.setMaterials({{material}});

    return node;
}

// Зона-триггер size, стоящая на земле узла.
void trigger(Node3D& node, const Vec3& size)
{
    auto& box = node.addComponent<BoxCollider>();
    box.setSize(size);
    box.setCenter({0.0f, size.y * 0.5f, 0.0f});
    box.setTrigger(true);
}

void hint(
    const Generator& generator,
    Node& parent,
    const std::string& name,
    const Vec3& position,
    const Vec3& size,
    const char* text
)
{
    Node3D& zone = at(parent, name, position);
    trigger(zone, size);
    generator.script(zone, "HintZone", {{"text", std::string(text)}});
}

template <typename Source>
void connect(Source& source, const char* event, Component& target, const char* method, const TypeRegistry& registry)
{
    ListValue targets;
    targets.items.push_back(
        RecordValue{
            .fields = {
                ComponentRef<>{target.owner()->id(), target.id()},
                std::string(method),
            }
        }
    );
    REQUIRE(setProperty(source, event, targets, registry));
}

Camera3D& cameraOf(Scene& scene)
{
    for (const auto& child : scene.root()->children()) {
        if (auto* camera = dynamic_cast<Camera3D*>(child.get())) {
            return *camera;
        }
    }
    FAIL("a new scene has a camera");
    throw std::logic_error("unreachable");
}

Label& label(Node& parent, const std::string& name, const std::string& text, float size)
{
    auto& node = parent.addChild<Label>(name);
    node.setText(text);
    node.setFontSize(size);

    return node;
}

void place(Control& control, const Vec2& anchorMin, const Vec2& anchorMax, const Vec2& offsetMin, const Vec2& offsetMax)
{
    RectTransform& rect = control.rectTransform();
    rect.setAnchorMin(anchorMin);
    rect.setAnchorMax(anchorMax);
    rect.setOffsetMin(offsetMin);
    rect.setOffsetMax(offsetMax);
}

// HUD витрины: здоровье, монетки, подсказки, вспышка удара и затемнение.
void addHud(const Generator& generator, Node& root, Interactor& interactor)
{
    auto& canvas = root.addChild<UiCanvas>("HUD");
    auto& flash = canvas.addChild<Panel>("Flash");
    place(flash, Vec2(0.0f), Vec2(1.0f), Vec2(0.0f), Vec2(0.0f));
    flash.setColor(Vec4(0.0f));
    auto& health = canvas.addChild<ProgressBar>("HealthBar");
    place(health, {0.0f, 0.0f}, {0.0f, 0.0f}, {24.0f, 24.0f}, {284.0f, 46.0f});
    Label& coins = label(canvas, "Coins", "", 24.0f);
    place(coins, {1.0f, 0.0f}, {1.0f, 0.0f}, {-240.0f, 20.0f}, {-24.0f, 52.0f});
    coins.setAlign(TextAlign::Right);
    auto& prompt = canvas.addChild<InteractionPrompt>("Prompt");
    place(prompt, {0.5f, 1.0f}, {0.5f, 1.0f}, {-300.0f, -150.0f}, {300.0f, -110.0f});
    prompt.setInteractor({interactor.owner()->id(), interactor.id()});
    Label& text = label(canvas, "Hint", "", 22.0f);
    place(text, {0.5f, 1.0f}, {0.5f, 1.0f}, {-560.0f, -96.0f}, {560.0f, -40.0f});
    text.setAlign(TextAlign::Center);
    text.setWrap(true);
    // Точка прицела: Interactor в режиме Look (вид от первого лица) берёт
    // то, что под ней; ShowcaseHud показывает её только тогда.
    auto& crosshair = canvas.addChild<Panel>("Crosshair");
    place(crosshair, Vec2(0.5f), Vec2(0.5f), Vec2(-3.0f), Vec2(3.0f));
    crosshair.setColor({1.0f, 1.0f, 1.0f, 0.8f});
    auto& fade = canvas.addChild<Panel>("Fade");
    place(fade, Vec2(0.0f), Vec2(1.0f), Vec2(0.0f), Vec2(0.0f));
    fade.setColor({0.0f, 0.0f, 0.0f, 1.0f});
    generator.script(canvas, "ShowcaseHud");
}

// Риги камеры игрока: от третьего лица (с начала), от первого и сверху (в
// своих зонах).
struct PlayerRigs {
    Node3D* third = nullptr;
    Node3D* first = nullptr;
    Node3D* top = nullptr;
};

// Игрок с ригами, взаимодействием, здоровьем, возрождением, HUD и меню паузы.
PlayerRigs addPlayer(const Generator& generator, Scene& scene, const Vec3& position)
{
    Node& root = *scene.root();
    Node3D& spawn = at(root, "Spawn", position);
    Node3D& player = at(root, "Player", position);
    player.setGroups({kPlayerGroup});
    player.addComponent<CharacterController>();
    Camera3D& camera = cameraOf(scene);
    camera.addComponent<CameraDirector>();
    player.addComponent<PlayerController>().setCamera({camera.id()});
    auto& interactor = player.addComponent<Interactor>();
    interactor.setMode(InteractMode::Ahead);
    interactor.setCamera({camera.id()});
    player.addComponent<Health>();
    player.addComponent<Respawner>().setSpawnPoint({spawn.id()});
    player.addComponent<InputContext>();
    generator.script(player, "Carrier", {{"camera", NodeRef{camera.id()}}});
    meshNode(player, "Body", builtin::kCapsuleMesh, generator.assets.playerMaterial, {0.0f, 1.0f, 0.0f});

    PlayerRigs rigs;
    rigs.third = &at(root, "Third Person Rig", position + Vec3(0.0f, 2.0f, 5.0f));
    auto& third = rigs.third->addComponent<ThirdPersonCamera>();
    third.setTarget({player.id()});
    third.setPriority(kDefaultRigPriority);
    rigs.first = &at(player, "First Person Rig", {0.0f, 1.65f, 0.0f});
    auto& first = rigs.first->addComponent<FirstPersonCamera>();
    first.setYawNode({player.id()});
    first.setInputEnabled(false);
    first.setPriority(0);
    rigs.top = &at(root, "Top Down Rig", position + Vec3(0.0f, 14.0f, 7.0f));
    auto& top = rigs.top->addComponent<FollowCamera>();
    top.setTarget({player.id()});
    top.setOffset({0.0f, 14.0f, 7.0f});
    top.setOffsetSpace(FollowSpace::World);
    top.setLookAtTarget(true);
    top.setPriority(0);

    addHud(generator, root, interactor);
    REQUIRE(scene.instantiate(Ref<Prefab>{generator.assets.pauseMenu}, root));

    return rigs;
}

ParticleEmitter& addEmitter(Node& parent, const std::string& name, ResourceId effect, const Vec3& position)
{
    auto& emitter = at(parent, name, position).addComponent<ParticleEmitter>();
    emitter.setEffect({effect});

    return emitter;
}

// Портал в сцену target: арка, вихрь искр, свечение и затемнение при входе.
void addPortal(const Generator& generator, Node& parent, const Vec3& position, ResourceId target, const char* text)
{
    Node3D& portal = block(
        parent,
        "Portal",
        BlockoutKind::Arch,
        {3.0f, 3.5f, 0.5f},
        position,
        builtin::kBlockoutOrangeMaterial
    );
    Node3D& gate = at(portal, "Gate", Vec3(0.0f));
    trigger(gate, {1.6f, 2.6f, 0.8f});
    generator.script(gate, "Portal", {{"target", ResourceRef{target}}});
    auto* swirl = static_cast<Node3D*>(
        addEmitter(portal, "Swirl", generator.assets.portalSparks, {0.0f, 1.4f, 0.0f}).owner()
    );
    swirl->transform().setRotation(Quat(glm::radians(Vec3(90.0f, 0.0f, 0.0f))));
    auto& glow = at<PointLight3D>(portal, "Glow", {0.0f, 1.5f, 0.5f});
    glow.setColor({0.5f, 0.4f, 1.0f});
    glow.setIntensity(300.0f);
    glow.setRange(6.0f);
    hint(generator, portal, "Portal Hint", {0.0f, 0.0f, 3.0f}, {6.0f, 3.0f, 3.0f}, text);
}

void addCampfire(const Generator& generator, Node& parent, const Vec3& position)
{
    Node3D& campfire = at(parent, "Campfire", position);
    addEmitter(campfire, "Flames", generator.assets.flames, {0.0f, 0.05f, 0.0f});
    addEmitter(campfire, "Smoke", generator.assets.smoke, {0.0f, 1.3f, 0.0f});
    addEmitter(campfire, "Embers", generator.assets.embers, {0.0f, 0.3f, 0.0f});
    constexpr int kLogs = 5;
    for (int i = 0; i < kLogs; ++i) {
        const float angle = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(kLogs);
        Node3D& log = meshNode(
            campfire,
            "Log " + std::to_string(i + 1),
            builtin::kCylinderMesh,
            builtin::kBlockoutDarkMaterial,
            {std::cos(angle) * 0.35f, 0.1f, std::sin(angle) * 0.35f}
        );
        log.transform().setScale({0.12f, 0.4f, 0.12f});
        log.transform().setRotation(Quat(Vec3(glm::half_pi<float>(), -angle, 0.0f)));
    }
    auto& light = at<PointLight3D>(campfire, "Fire Light", {0.0f, 0.8f, 0.0f});
    light.setColor({1.0f, 0.55f, 0.2f});
    light.setIntensity(900.0f);
    light.setRange(12.0f);
}

void addCoins(const Generator& generator, Node& parent, const Vec3& from, const Vec3& step, int count)
{
    for (int i = 0; i < count; ++i) {
        Node3D& coin = at(
            parent,
            "Coin " + std::to_string(i + 1),
            from + step * static_cast<float>(i) + Vec3(0.0f, 1.0f, 0.0f)
        );
        coin.addComponent<Rotator>().setSpeed(120.0f);
        auto& sway = coin.addComponent<Oscillator>();
        sway.setPositionAmplitude({0.0f, 0.15f, 0.0f});
        sway.setPhase(static_cast<float>(i) / static_cast<float>(count));
        coin.addComponent<SphereCollider>().setTrigger(true);
        coin.addComponent<Pickup>().setItem("coin");
        // Ребром к игроку: поворот - у модели, качание и вращение - у монетки,
        // поэтому монетка качается вверх-вниз, а не вдоль своей наклонённой оси.
        Node3D& model = meshNode(coin, "Model", builtin::kCylinderMesh, generator.assets.coinMaterial, Vec3(0.0f));
        model.transform().setScale({0.5f, 0.06f, 0.5f});
        model.transform().setRotation(Quat(glm::radians(Vec3(90.0f, 0.0f, 0.0f))));
    }
}

void cameraZone(
    const Generator& generator,
    Node& parent,
    const std::string& name,
    const Vec3& size,
    const PlayerRigs& rigs,
    const Node3D& rig
)
{
    Node3D& zone = at(parent, name, Vec3(0.0f));
    trigger(zone, size);
    generator.script(zone, "CameraZone", {{"rig", NodeRef{rig.id()}}, {"fallback", NodeRef{rigs.third->id()}}});
}

void buildVillage(const Generator& generator, Scene& scene)
{
    const Assets& assets = generator.assets;
    editor::buildNewScene(scene, "Village");
    Node& root = *scene.root();
    block(
        root,
        "Ground",
        BlockoutKind::Box,
        {80.0f, 1.0f, 80.0f},
        {0.0f, -1.0f, 0.0f},
        builtin::kBlockoutFloorMaterial
    );
    const PlayerRigs rigs = addPlayer(generator, scene, {0.0f, 0.1f, 6.0f});
    hint(generator, root, "Controls Hint", {0.0f, 0.0f, 6.0f}, {6.0f, 3.0f, 6.0f}, "showcase.hint.controls");

    addCoins(generator, root, {-2.0f, 0.0f, 2.0f}, {1.0f, 0.0f, -1.0f}, 5);
    hint(generator, root, "Coins Hint", {0.0f, 0.0f, 1.0f}, {6.0f, 3.0f, 2.0f}, "showcase.hint.coins");
    addCampfire(generator, root, {-5.0f, 0.0f, -2.0f});
    hint(generator, root, "Fire Hint", {-5.0f, 0.0f, -2.0f}, {5.0f, 3.0f, 5.0f}, "showcase.hint.fire");

    Node3D& lava = block(
        root,
        "Lava",
        BlockoutKind::Box,
        {3.0f, 0.05f, 3.0f},
        {5.0f, 0.0f, -4.0f},
        builtin::kBlockoutRedMaterial
    );
    trigger(lava, {3.0f, 1.0f, 3.0f});
    auto& burn = lava.addComponent<DamageZone>();
    burn.setDamageOnEnter(10.0f);
    burn.setDamagePerSecond(10.0f);
    hint(generator, root, "Lava Hint", {5.0f, 0.0f, -4.0f}, {6.0f, 3.0f, 6.0f}, "showcase.hint.lava");

    // Ящики - экземпляры одного префаба.
    for (int i = 0; i < 6; ++i) {
        auto* crate = dynamic_cast<Node3D*>(scene.instantiate(Ref<Prefab>{assets.crate}, root));
        REQUIRE(crate);
        crate->setName("Crate " + std::to_string(i + 1));
        crate->transform().setPosition(
            {7.0f + static_cast<float>(i % 3) * 1.05f, 0.5f + static_cast<float>(i / 3) * 1.05f, 1.0f}
        );
    }

    // Хижина: внутри вид от первого лица.
    Node3D& hut = at(root, "Hut", {-12.0f, 0.0f, -12.0f});
    const ResourceId wall = builtin::kBlockoutWallMaterial;
    block(hut, "Back", BlockoutKind::Box, {7.0f, 3.0f, 0.3f}, {0.0f, 0.0f, -3.5f}, wall);
    block(hut, "Left", BlockoutKind::Box, {0.3f, 3.0f, 7.0f}, {-3.5f, 0.0f, 0.0f}, wall);
    block(hut, "Right", BlockoutKind::Box, {0.3f, 3.0f, 7.0f}, {3.5f, 0.0f, 0.0f}, wall);
    block(hut, "Front Left", BlockoutKind::Box, {2.5f, 3.0f, 0.3f}, {-2.25f, 0.0f, 3.5f}, wall);
    block(hut, "Front Right", BlockoutKind::Box, {2.5f, 3.0f, 0.3f}, {2.25f, 0.0f, 3.5f}, wall);
    block(hut, "Roof", BlockoutKind::Ramp, {7.6f, 1.6f, 7.6f}, {0.0f, 3.0f, 0.0f}, builtin::kBlockoutRedMaterial);
    auto& lamp = at<PointLight3D>(hut, "Lamp", {0.0f, 2.5f, 0.0f});
    lamp.setColor({1.0f, 0.8f, 0.55f});
    lamp.setIntensity(150.0f);
    lamp.setRange(7.0f);
    cameraZone(generator, hut, "First Person Zone", {6.6f, 3.0f, 6.6f}, rigs, *rigs.first);
    hint(generator, hut, "First Person Hint", Vec3(0.0f), {6.6f, 3.0f, 6.6f}, "showcase.hint.firstPerson");

    // Двор за низким забором: вид сверху.
    Node3D& yard = at(root, "Yard", {14.0f, 0.0f, -12.0f});
    block(yard, "Grass", BlockoutKind::Box, {10.0f, 0.02f, 10.0f}, Vec3(0.0f), builtin::kBlockoutGreenMaterial);
    for (const auto& [name, offset, size] : std::vector<std::tuple<const char*, Vec3, Vec3>>{
             {"Fence North", {0.0f, 0.0f, -5.0f}, {10.0f, 0.6f, 0.15f}},
             {"Fence East", {5.0f, 0.0f, 0.0f}, {0.15f, 0.6f, 10.0f}},
             {"Fence West", {-5.0f, 0.0f, -2.5f}, {0.15f, 0.6f, 5.0f}},
         }) {
        block(yard, name, BlockoutKind::Box, size, offset, builtin::kBlockoutDarkMaterial);
    }
    cameraZone(generator, yard, "Top Down Zone", {10.0f, 3.0f, 10.0f}, rigs, *rigs.top);
    hint(generator, yard, "Top Down Hint", Vec3(0.0f), {10.0f, 3.0f, 10.0f}, "showcase.hint.topDown");

    // Платформа едет между двумя точками и поднимает игрока к контрольной точке.
    Node3D& from = at(root, "Platform From", {12.0f, 0.2f, 4.0f});
    Node3D& to = at(root, "Platform To", {12.0f, 3.5f, -2.0f});
    Node3D& platform = block(
        root,
        "Platform",
        BlockoutKind::Box,
        {3.0f, 0.4f, 3.0f},
        from.transform().position(),
        builtin::kBlockoutGreenMaterial
    );
    platform.addComponent<RigidBody>().setMotion(BodyMotion::Kinematic);
    auto& mover = platform.addComponent<PathMover>();
    mover.setPoints({{from.id()}, {to.id()}});
    mover.setWait(1.5f);
    block(root, "Ledge", BlockoutKind::Box, {4.0f, 0.4f, 3.0f}, {12.0f, 3.3f, -4.5f}, builtin::kBlockoutGreyMaterial);
    Node3D& checkpoint = at(root, "Checkpoint", {12.0f, 3.7f, -4.5f});
    trigger(checkpoint, {3.0f, 2.0f, 2.0f});
    checkpoint.addComponent<Checkpoint>();
    hint(generator, root, "Platform Hint", {12.0f, 0.0f, 6.5f}, {4.0f, 3.0f, 2.0f}, "showcase.hint.platform");

    Node3D& abyss = at(root, "Abyss", {0.0f, -20.0f, 0.0f});
    trigger(abyss, {400.0f, 2.0f, 400.0f});
    abyss.addComponent<KillZone>();

    addPortal(generator, root, {0.0f, 0.0f, -20.0f}, assets.cave, "showcase.hint.portal");
    Node3D& workshopDoor = at(root, "Workshop Door", {-20.0f, 0.0f, 2.0f});
    workshopDoor.transform().setRotation(Quat(glm::radians(Vec3(0.0f, 90.0f, 0.0f))));
    addPortal(generator, workshopDoor, Vec3(0.0f), assets.workshop, "showcase.hint.workshop");
}

// Мастерская: верёвка на скреплениях, калитка на петле, ящик на пружине,
// ледяной скат и прыгучие мячи.
void buildWorkshop(const Generator& generator, Scene& scene)
{
    const Assets& assets = generator.assets;
    editor::buildNewScene(scene, "Workshop");
    Node& root = *scene.root();
    block(root, "Floor", BlockoutKind::Box, {40.0f, 1.0f, 40.0f}, {0.0f, -1.0f, 0.0f}, builtin::kBlockoutFloorMaterial);
    const PlayerRigs rigs = addPlayer(generator, scene, {0.0f, 0.1f, 8.0f});
    hint(generator, root, "Workshop Hint", {0.0f, 0.0f, 8.0f}, {6.0f, 3.0f, 6.0f}, "showcase.hint.workshop");

    // Перекладина и верёвка из построителя цепей редактора с фонарём на конце.
    block(root, "Beam", BlockoutKind::Box, {6.0f, 0.3f, 0.3f}, {-6.0f, 5.0f, 0.0f}, builtin::kBlockoutDarkMaterial);
    Node3D& lantern = meshNode(root, "Lantern", builtin::kSphereMesh, assets.coinMaterial, {-6.0f, 1.6f, 0.0f});
    lantern.transform().setScale(Vec3(0.4f));
    lantern.addComponent<RigidBody>().setMass(1.0f);
    lantern.addComponent<SphereCollider>().setRadius(0.5f);
    auto& lanternLight = at<PointLight3D>(lantern, "Light", Vec3(0.0f));
    lanternLight.setColor({1.0f, 0.75f, 0.4f});
    lanternLight.setIntensity(200.0f);
    lanternLight.setRange(6.0f);
    auto rope = editor::buildChain(
        {.start = {-6.0f, 4.85f, 0.0f},
         .end = {-6.0f, 1.8f, 0.0f},
         .spacing = 0.3f,
         .radius = 0.04f,
         .linkMass = 0.3f,
         .joint = editor::ChainLinkJoint::Point,
         .attachStart = true,
         .attachEnd = true},
        {.start = 0, .end = lantern.id()}
    );
    REQUIRE(rope);
    rope->setName("Rope");
    root.addChild(std::move(rope));
    hint(generator, root, "Rope Hint", {-6.0f, 0.0f, 0.0f}, {4.0f, 3.0f, 4.0f}, "showcase.hint.rope");

    // Калитка на петле у левого края.
    Node3D& gate = meshNode(root, "Gate", builtin::kCubeMesh, assets.crateMaterial, {0.0f, 1.0f, 0.0f});
    gate.transform().setScale({2.0f, 2.0f, 0.1f});
    gate.addComponent<RigidBody>().setMass(5.0f);
    gate.addComponent<BoxCollider>();
    auto& hinge = gate.addComponent<HingeJoint>();
    hinge.setAxis({0.0f, 1.0f, 0.0f});
    hinge.setAnchor({-0.5f, 0.0f, 0.0f});
    block(
        root,
        "Gate Post",
        BlockoutKind::Box,
        {0.2f, 2.2f, 0.2f},
        {-1.15f, 0.0f, 0.0f},
        builtin::kBlockoutDarkMaterial
    );
    hint(generator, root, "Gate Hint", {0.0f, 0.0f, 1.5f}, {4.0f, 3.0f, 3.0f}, "showcase.hint.gate");

    // Ящик на пружине под перекладиной.
    block(
        root,
        "Spring Beam",
        BlockoutKind::Box,
        {2.0f, 0.3f, 0.3f},
        {5.0f, 5.0f, 0.0f},
        builtin::kBlockoutDarkMaterial
    );
    Node3D& weight = meshNode(root, "Spring Crate", builtin::kCubeMesh, assets.crateMaterial, {5.0f, 3.5f, 0.0f});
    weight.addComponent<RigidBody>().setMass(2.0f);
    weight.addComponent<BoxCollider>();
    auto& spring = weight.addComponent<DistanceJoint>();
    spring.setAnchor({0.0f, 0.5f, 0.0f});
    spring.setConnectedAnchor({5.0f, 4.85f, 0.0f});
    spring.setMinDistance(0.3f);
    spring.setMaxDistance(1.0f);
    spring.setSpring({.frequency = 1.5f, .damping = 0.1f});
    hint(generator, root, "Spring Hint", {5.0f, 0.0f, 0.0f}, {3.0f, 3.0f, 3.0f}, "showcase.hint.spring");

    // Ледяной скат и ящик на нём.
    Node3D& slope = block(
        root,
        "Ice Slope",
        BlockoutKind::Ramp,
        {3.0f, 2.0f, 8.0f},
        {-10.0f, 0.0f, -14.0f},
        builtin::kBlockoutBlueMaterial
    );
    slope.getComponent<MeshCollider>()->setMaterial({assets.ice});
    Node3D& sled = meshNode(root, "Ice Crate", builtin::kCubeMesh, assets.crateMaterial, {-10.0f, 2.3f, -7.0f});
    sled.transform().setScale(Vec3(0.6f));
    sled.addComponent<RigidBody>();
    sled.addComponent<BoxCollider>().setMaterial({assets.ice});
    block(
        root,
        "Ice Floor",
        BlockoutKind::Box,
        {3.0f, 0.02f, 8.0f},
        {-10.0f, 0.0f, -18.0f},
        builtin::kBlockoutBlueMaterial
    )
        .getComponent<MeshCollider>()
        ->setMaterial({assets.ice});
    hint(generator, root, "Ice Hint", {-10.0f, 0.0f, -14.0f}, {3.0f, 3.0f, 8.0f}, "showcase.hint.ice");

    // Прыгучие мячи падают с разной высоты.
    for (int i = 0; i < 3; ++i) {
        Node3D& ball = meshNode(
            root,
            "Ball " + std::to_string(i + 1),
            builtin::kSphereMesh,
            builtin::kBlockoutRedMaterial,
            {7.0f + static_cast<float>(i) * 1.5f, 3.0f + static_cast<float>(i) * 1.5f, -8.0f}
        );
        ball.transform().setScale(Vec3(0.6f));
        ball.addComponent<RigidBody>().setMass(0.5f);
        ball.addComponent<SphereCollider>().setMaterial({assets.bouncy});
    }
    hint(generator, root, "Balls Hint", {8.5f, 0.0f, -8.0f}, {6.0f, 3.0f, 4.0f}, "showcase.hint.balls");

    // Цепной мост между двумя столбами, оба конца закреплены; над ним
    // камера наблюдения, пока игрок рядом.
    block(
        root,
        "Bridge Post A",
        BlockoutKind::Box,
        {0.4f, 2.6f, 0.4f},
        {14.0f, 0.0f, 2.2f},
        builtin::kBlockoutDarkMaterial
    );
    block(
        root,
        "Bridge Post B",
        BlockoutKind::Box,
        {0.4f, 2.6f, 0.4f},
        {14.0f, 0.0f, -6.2f},
        builtin::kBlockoutDarkMaterial
    );
    auto bridge = editor::buildChain(
        {.start = {14.0f, 2.5f, 1.9f},
         .end = {14.0f, 2.5f, -5.9f},
         .spacing = 0.3f,
         .radius = 0.07f,
         .linkMass = 0.8f,
         .joint = editor::ChainLinkJoint::SwingTwist,
         .attachStart = true,
         .attachEnd = true},
        {}
    );
    REQUIRE(bridge);
    bridge->setName("Chain Bridge");
    root.addChild(std::move(bridge));
    Node3D& watchRig = at(root, "Bridge Camera", {19.0f, 4.0f, 4.0f});
    auto& watch = watchRig.addComponent<StaticCamera>();
    watch.setTarget({root.find("Player")->id()});
    watch.setPriority(0);
    Node3D& bridgeArea = at(root, "Bridge Area", {14.0f, 0.0f, -2.0f});
    cameraZone(generator, bridgeArea, "Watch Zone", {5.0f, 3.0f, 10.0f}, rigs, watchRig);
    hint(generator, root, "Chain Hint", {14.0f, 0.0f, -2.0f}, {5.0f, 3.0f, 9.0f}, "showcase.hint.chain");

    // Решётка на слайдере: мотор держит её внизу, рычаг поднимает.
    block(
        root,
        "Gate Pillar L",
        BlockoutKind::Box,
        {0.5f, 3.4f, 0.5f},
        {-1.9f, 0.0f, -12.0f},
        builtin::kBlockoutGreyMaterial
    );
    block(
        root,
        "Gate Pillar R",
        BlockoutKind::Box,
        {0.5f, 3.4f, 0.5f},
        {1.9f, 0.0f, -12.0f},
        builtin::kBlockoutGreyMaterial
    );
    Node3D& portcullis = meshNode(
        root,
        "Portcullis",
        builtin::kCubeMesh,
        builtin::kBlockoutDarkMaterial,
        {0.0f, 1.3f, -12.0f}
    );
    portcullis.transform().setScale({3.2f, 2.6f, 0.2f});
    portcullis.addComponent<RigidBody>().setMass(40.0f);
    portcullis.addComponent<BoxCollider>();
    auto& slider = portcullis.addComponent<SliderJoint>();
    slider.setAxis({0.0f, 1.0f, 0.0f});
    slider.setLimits({.enabled = true, .min = 0.0f, .max = 2.4f});
    slider.setMotor(JointMotorMode::Position);
    slider.setMotorTarget(0.0f);
    slider.setMaxMotorForce(5000.0f);
    Node3D& lever = at(root, "Lever", {3.2f, 0.0f, -10.5f});
    meshNode(lever, "Base", builtin::kCubeMesh, builtin::kBlockoutGreyMaterial, {0.0f, 0.2f, 0.0f})
        .transform()
        .setScale({0.5f, 0.4f, 0.5f});
    Node3D& handle = at(lever, "Handle", {0.0f, 0.4f, 0.0f});
    handle.transform().setRotationDegrees({35.0f, 0.0f, 0.0f});
    meshNode(handle, "Stick", builtin::kCylinderMesh, builtin::kBlockoutRedMaterial, {0.0f, 0.4f, 0.0f})
        .transform()
        .setScale({0.08f, 0.4f, 0.08f});
    auto& leverBox = lever.addComponent<BoxCollider>();
    leverBox.setSize({0.5f, 0.4f, 0.5f});
    leverBox.setCenter({0.0f, 0.2f, 0.0f});
    auto& pull = lever.addComponent<Interactable>();
    pull.setPrompt("showcase.prompt.lever");
    Component& leverScript = generator.script(lever, "Lever", {{"gate", NodeRef{portcullis.id()}}});
    connect(pull, "onInteract", leverScript, "toggle", generator.registry);
    hint(generator, root, "Lever Hint", {1.5f, 0.0f, -9.5f}, {5.0f, 3.0f, 3.0f}, "showcase.hint.lever");

    // Лампа на конусном скреплении: качается, если её толкнуть.
    block(
        root,
        "Lamp Arm",
        BlockoutKind::Box,
        {1.6f, 0.2f, 0.2f},
        {-3.0f, 3.0f, -6.0f},
        builtin::kBlockoutDarkMaterial
    );
    Node3D& lamp = meshNode(root, "Swing Lamp", builtin::kSphereMesh, assets.coinMaterial, {-3.0f, 1.7f, -6.0f});
    lamp.transform().setScale(Vec3(0.5f));
    lamp.addComponent<RigidBody>().setMass(2.0f);
    lamp.addComponent<SphereCollider>().setRadius(0.5f);
    auto& cone = lamp.addComponent<ConeJoint>();
    cone.setAnchor({0.0f, 2.6f, 0.0f});
    cone.setAxis({0.0f, -1.0f, 0.0f});
    cone.setHalfConeAngle(40.0f);
    auto& lampLight = at<PointLight3D>(lamp, "Light", Vec3(0.0f));
    lampLight.setColor({1.0f, 0.85f, 0.6f});
    lampLight.setIntensity(150.0f);
    lampLight.setRange(5.0f);
    hint(generator, root, "Lamp Hint", {-3.0f, 0.0f, -6.0f}, {3.0f, 3.0f, 3.0f}, "showcase.hint.lamp");

    // Вертушка на петле с мотором.
    Node3D& turnstile = at(root, "Turnstile", {8.5f, 0.45f, -14.0f});
    turnstile.addComponent<RigidBody>().setMass(20.0f);
    for (const auto& [name, size] : std::vector<std::pair<const char*, Vec3>>{
             {"Arm X", {3.2f, 0.3f, 0.3f}},
             {"Arm Z", {0.3f, 0.3f, 3.2f}},
         }) {
        meshNode(turnstile, name, builtin::kCubeMesh, builtin::kBlockoutOrangeMaterial, Vec3(0.0f))
            .transform()
            .setScale(size);
        auto& box = turnstile.addComponent<BoxCollider>();
        box.setSize(size);
    }
    auto& spin = turnstile.addComponent<HingeJoint>();
    spin.setAxis({0.0f, 1.0f, 0.0f});
    spin.setMotor(JointMotorMode::Velocity);
    spin.setMotorTarget(90.0f);
    spin.setMaxMotorForce(2000.0f);
    hint(generator, root, "Turnstile Hint", {8.5f, 0.0f, -11.0f}, {5.0f, 3.0f, 2.0f}, "showcase.hint.turnstile");

    // Башня из склеенных ящиков: скрепления ломаются от сильного удара.
    NodeRef below;
    for (int i = 0; i < 3; ++i) {
        Node3D& piece = meshNode(
            root,
            "Glued Crate " + std::to_string(i + 1),
            builtin::kCubeMesh,
            assets.crateMaterial,
            {-5.0f, 0.5f + static_cast<float>(i), -12.0f}
        );
        piece.addComponent<RigidBody>().setMass(3.0f);
        piece.addComponent<BoxCollider>();
        if (below.id != 0) {
            auto& glue = piece.addComponent<FixedJoint>();
            glue.setConnectedBody(below);
            glue.setBreakForce(400.0f);
        }
        below = {piece.id()};
    }
    hint(generator, root, "Tower Hint", {-5.0f, 0.0f, -10.0f}, {3.0f, 3.0f, 3.0f}, "showcase.hint.tower");

    // Ящики и бочки, которые можно носить и бросать.
    for (int i = 0; i < 3; ++i) {
        auto* crate = dynamic_cast<Node3D*>(scene.instantiate(Ref<Prefab>{assets.crate}, root));
        REQUIRE(crate);
        crate->setName("Crate " + std::to_string(i + 1));
        crate->transform().setPosition({-3.0f + static_cast<float>(i) * 1.2f, 0.5f, 4.0f});
    }
    for (int i = 0; i < 3; ++i) {
        Node3D& barrel = meshNode(
            root,
            "Barrel " + std::to_string(i + 1),
            builtin::kCylinderMesh,
            builtin::kBlockoutRedMaterial,
            {3.0f + static_cast<float>(i) * 0.9f, 0.6f, 4.0f}
        );
        barrel.transform().setScale({0.4f, 0.6f, 0.4f});
        barrel.addComponent<RigidBody>().setMass(4.0f);
        barrel.addComponent<CylinderCollider>();
        barrel.addComponent<Interactable>().setPrompt("showcase.prompt.pickUp");
        generator.script(barrel, "Carriable");
    }
    Node3D& rock = meshNode(root, "Rock", builtin::kSphereMesh, builtin::kBlockoutGreyMaterial, {6.0f, 0.8f, 6.5f});
    rock.transform().setScale({1.4f, 0.8f, 1.0f});
    rock.addComponent<RigidBody>().setMass(30.0f);
    rock.addComponent<ConvexCollider>().setSource(MeshSource::Renderer);
    hint(generator, root, "Carry Hint", {0.0f, 0.0f, 4.0f}, {8.0f, 3.0f, 2.5f}, "showcase.hint.carry");
    hint(generator, root, "Shapes Hint", {5.0f, 0.0f, 5.5f}, {4.0f, 3.0f, 3.0f}, "showcase.hint.shapes");

    // Змея: цепь тел, мышцы гонят по ней волну.
    auto snake = editor::buildBodyChain(
        {.name = "Snake", .position = {9.0f, 0.15f, 10.0f}, .segments = 12, .length = 3.0f, .radius = 0.12f}
    );
    REQUIRE(snake);
    auto* snakeChain = snake->getComponent<PhysicsChain>();
    REQUIRE(snakeChain);
    snakeChain->setSideGrip(0.9f);
    snakeChain->setForwardGrip(0.1f);
    snakeChain->setStiffness(40.0f);
    snakeChain->setMaxTorque(60.0f);
    generator.script(*snake, "Snake");
    root.addChild(std::move(snake));
    hint(generator, root, "Snake Hint", {9.0f, 0.0f, 11.0f}, {6.0f, 3.0f, 6.0f}, "showcase.hint.snake");

    auto& spot = at<SpotLight3D>(root, "Spot", {0.0f, 7.0f, -4.0f});
    spot.transform().setRotation(Quat(glm::radians(Vec3(-70.0f, 0.0f, 0.0f))));
    spot.setColor({0.8f, 0.9f, 1.0f});
    spot.setIntensity(4000.0f);
    spot.setRange(15.0f);
    spot.setOuterAngleDegrees(35.0f);
    addPortal(generator, root, {0.0f, 0.0f, 14.0f}, assets.village, "showcase.hint.back");
}

void buildCave(const Generator& generator, Scene& scene)
{
    const Assets& assets = generator.assets;
    editor::buildNewScene(scene, "Cave");
    Node& root = *scene.root();
    // Пасмурный вечер: солнце низко и тускло, свет даёт факел.
    if (auto* sun = dynamic_cast<DirectionalLight3D*>(root.find("Sun"))) {
        sun->setIntensity(sun->intensity() * 0.2f);
        sun->transform().setRotation(Quat(glm::radians(Vec3(-12.0f, 40.0f, 0.0f))));
    }
    cameraOf(scene).setExposure(kCaveExposure);
    block(root, "Floor", BlockoutKind::Box, {30.0f, 1.0f, 30.0f}, {0.0f, -1.0f, 0.0f}, builtin::kBlockoutDarkMaterial);
    constexpr int kRocks = 8;
    for (int i = 0; i < kRocks; ++i) {
        const float angle = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(kRocks);
        Node3D& rock = block(
            root,
            "Rock " + std::to_string(i + 1),
            BlockoutKind::Cylinder,
            Vec3(1.0f),
            {std::cos(angle) * 11.0f, 0.0f, std::sin(angle) * 11.0f},
            builtin::kBlockoutGreyMaterial
        );
        rock.getComponent<BlockoutShape>()->setRadius(1.0f + static_cast<float>(i % 3) * 0.4f);
        rock.getComponent<BlockoutShape>()->setHeight(3.0f + static_cast<float>(i % 4));
    }
    addEmitter(root, "Rain", assets.rain, {0.0f, 12.0f, 0.0f});
    Node3D& torch = at(root, "Torch", {3.0f, 0.0f, 0.0f});
    addEmitter(torch, "Flames", assets.flames, {0.0f, 1.45f, 0.0f});
    static_cast<Node3D*>(torch.find("Flames"))->transform().setScale(Vec3(0.5f));
    auto& light = at<PointLight3D>(torch, "Torch Light", {0.0f, 2.0f, 0.0f});
    light.setColor({1.0f, 0.6f, 0.25f});
    light.setIntensity(500.0f);
    light.setRange(9.0f);
    meshNode(torch, "Pole", builtin::kCylinderMesh, builtin::kBlockoutDarkMaterial, {0.0f, 0.7f, 0.0f})
        .transform()
        .setScale({0.1f, 0.7f, 0.1f});

    // Пруд: сетка с шейдером воды над полом выше самых глубоких провалов волн.
    Node3D& pond = meshNode(root, "Pond", assets.pondMesh, assets.waterMaterial, {-4.0f, 0.15f, -3.0f});
    pond.transform().setScale(Vec3(0.6f));

    auto& spot = at<SpotLight3D>(root, "Searchlight", {8.0f, 5.0f, 6.0f});
    spot.transform().setRotation(Quat(glm::radians(Vec3(-35.0f, 40.0f, 0.0f))));
    spot.setColor({0.9f, 0.95f, 1.0f});
    spot.setIntensity(6000.0f);
    spot.setRange(20.0f);
    spot.setOuterAngleDegrees(25.0f);

    addPlayer(generator, scene, {0.0f, 0.1f, 5.0f});
    hint(generator, root, "Cave Hint", {0.0f, 0.0f, 5.0f}, {6.0f, 3.0f, 6.0f}, "showcase.hint.cave");
    addPortal(generator, root, {0.0f, 0.0f, 9.0f}, assets.village, "showcase.hint.back");
}

void buildMenu(const Generator& generator, Scene& scene)
{
    auto& root = scene.createRoot<Node>("Menu");
    root.addChild<Camera3D>("Camera");
    auto& canvas = root.addChild<UiCanvas>("Canvas");
    auto& center = canvas.addChild<Center>("Center");
    center.setAnchorPreset(AnchorPreset::Full);
    auto& column = center.addChild<VBox>("Column");
    column.setSeparation(16.0f);
    label(column, "Title", "showcase.title", 48.0f).setTranslate(true);
    for (const auto& [name, text, method] : std::vector<std::tuple<const char*, const char*, const char*>>{
             {"Play", "showcase.play", "loadScene"},
             {"Quit", "showcase.quit", "quitGame"},
         }) {
        auto& button = column.addChild<Button>(name);
        button.setText(text);
        button.setTranslate(true);
        button.rectTransform().setMinSize({260.0f, 48.0f});
        auto& actions = button.addComponent<MenuActions>();
        if (std::string_view(name) == "Play") {
            actions.targetScene = {generator.assets.village};
            actions.inBackground = true;
        }
        connect(button, "onPressed", actions, method, generator.registry);
    }
}

// Шаблон меню паузы движка, у которого "Главное меню" ведёт в меню витрины.
void writePauseMenu(Generator& generator)
{
    const fs::path file = fs::path("ui") / "PauseMenu.yprefab";
    auto json = readJsonFile(fs::path(YQLORA_ASSETS_DIR) / "templates" / "ui" / "Pause Menu.yprefab");
    REQUIRE(json);
    bool patched = false;
    const std::function<void(nlohmann::json&)> walk = [&](nlohmann::json& node) {
        const auto properties = node.find("properties");
        if (properties != node.end() && properties->contains("onPressed")) {
            for (const auto& target : (*properties)["onPressed"]) {
                if (target.value("method", "") != "loadScene") {
                    continue;
                }
                for (auto& component : node["components"]) {
                    if (component.value("type", "") == "MenuActions") {
                        component["properties"]["targetScene"] = idToJson(generator.assets.menu);
                        patched = true;
                    }
                }
            }
        }
        if (node.contains("children")) {
            for (auto& child : node["children"]) {
                walk(child);
            }
        }
    };
    walk(json->contains("root") ? (*json)["root"] : *json);
    REQUIRE(patched);
    REQUIRE(writeJsonFile(kShowcase / file, *json));
    generator.assets.pauseMenu = generator.add(file);
}

// --- Проверки ------------------------------------------------------------

struct Showcase {
    // Проверки играют копию: проект пишет кэш импорта и .meta в свою
    // папку, а пример в репозитории должен оставаться как есть.
    Showcase()
        : directory(test::freshDirectory("showcase"))
    {
        REQUIRE(module.load(YQLORA_SHOWCASE_MODULE));
        addImportLoaders(services.resources());
        fs::copy(kShowcase, directory, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
        project = Project::open(directory, registry);
        REQUIRE(project);
        services.setProject(&*project);
        game.setPlaying(true);
    }

    ~Showcase()
    {
        services.setProject(nullptr);
    }

    ResourceId id(const char* file) const
    {
        const ResourceId found = project->resources().id(file);
        REQUIRE(found != 0);

        return found;
    }

    SceneRequests& scenes()
    {
        return *game.system<SceneRequests>();
    }

    void run(float seconds)
    {
        for (int i = 0; i < static_cast<int>(seconds * kFramesPerSecond); ++i) {
            services.resources().publishLoaded();
            game.advance(kFrame);
        }
    }

    test::EngineRegistry registry;
    GameModule module{registry};
    fs::path directory;
    Input input;
    EngineServices services{input, registry};
    std::optional<Project> project;
    Scene game{services};
};

// Предел ожидания загрузки в фоне - по часам: пустой кадр длится
// микросекунды, и рабочий поток за число кадров не успевает.
constexpr auto kLoadTimeout = std::chrono::seconds(30);

// Ждёт, пока уровень сменится на сцену name, шагая кадры (загрузка в фоне).
bool waitForLevel(Showcase& showcase, const std::string& name)
{
    const auto deadline = std::chrono::steady_clock::now() + kLoadTimeout;
    while (std::chrono::steady_clock::now() < deadline) {
        std::this_thread::yield();
        showcase.services.resources().publishLoaded();
        showcase.game.advance(kFrame);
        if (showcase.scenes().current() && showcase.scenes().current()->name() == name) {
            return true;
        }
    }

    return false;
}

template <typename T>
T* findInLevel(Showcase& showcase, const std::string& path)
{
    Node* level = showcase.scenes().current();
    Node* node = level ? level->find(path) : nullptr;
    if constexpr (std::is_base_of_v<Node, T>) {
        return dynamic_cast<T*>(node);
    } else {
        return node ? node->getComponent<T>() : nullptr;
    }
}

} // namespace

TEST_CASE("Showcase: regenerate" * doctest::skip())
{
    test::EngineRegistry registry;
    GameModule module{registry};
    REQUIRE(module.load(YQLORA_SHOWCASE_MODULE));
    Input input;
    EngineServices services{input, registry};
    addImportLoaders(services.resources());
    // Как редактор: ID вложенных ресурсов (меш пруда) пишутся в .meta.
    services.resources().setMetaPolicy(MetaPolicy::Import);
    SceneSerializer serializer(registry);
    // Своё (скрипты, шейдер, картинка, сетка) остаётся; пишется заново
    // только то, что делает генератор, и все .meta.
    for (const char* folder :
         {"scenes", "effects", "materials", "physics", "prefabs", "ui", "translations", "settings", ".build"}) {
        fs::remove_all(kShowcase / folder);
    }
    for (const auto& entry : fs::recursive_directory_iterator(kShowcase)) {
        if (entry.path().extension() == ResourceDatabase::metaExtension()) {
            fs::remove(entry.path());
        }
    }
    for (const char* folder : {"scenes", "effects", "materials", "physics", "prefabs", "ui", "translations"}) {
        fs::create_directories(kShowcase / folder);
    }
    auto project = Project::create(kShowcase, "Showcase", registry);
    REQUIRE(project);
    services.setProject(&*project);
    Generator generator{registry, services, *project, {}};
    Assets& assets = generator.assets;

    // Материалы.
    const auto material = [&](const char* name, const MaterialData& data) {
        const fs::path file = fs::path("materials") / (std::string(name) + ".ymat");
        REQUIRE(writeMaterialFile(kShowcase / file, data));

        return generator.add(file);
    };
    MaterialData player;
    player.values["baseColor"] = {0.2f, 0.4f, 0.85f, 1.0f};
    player.values["roughness"] = {0.45f};
    assets.playerMaterial = material("Player", player);
    MaterialData coin;
    coin.values["baseColor"] = {1.0f, 0.78f, 0.3f, 1.0f};
    coin.values["metallic"] = {1.0f};
    coin.values["roughness"] = {0.3f};
    assets.coinMaterial = material("Coin", coin);
    // Сетка блокаута по UV меша: клетки едут вместе с ящиком.
    MaterialData crate{.shader = builtin::kBlockoutShader};
    crate.values["baseColor"] = {0.95f, 0.55f, 0.15f, 1.0f};
    crate.values["lineColor"] = {0.6f, 0.32f, 0.05f, 1.0f};
    crate.values["projection"] = {1.0f};
    assets.crateMaterial = material("Crate", crate);
    const ResourceId flameTexture = generator.add(fs::path("textures") / "Flames.png");
    MaterialData flame{.shader = builtin::kParticleUnlitShader, .blend = MaterialBlend::Additive};
    flame.values["intensity"] = {2.5f};
    flame.textures["baseColorMap"] = flameTexture;
    assets.flameMaterial = material("Flame", flame);
    const ResourceId waterShader = generator.add(fs::path("shaders") / "Water.yshader");
    // Пруд невелик: волны ниже и короче, чем по умолчанию у шейдера.
    MaterialData water{.shader = waterShader, .blend = MaterialBlend::Transparent, .cull = MaterialCull::None};
    water.values["waveHeight"] = {0.05f};
    water.values["waveLength"] = {2.5f};
    assets.waterMaterial = material("Water", water);

    // Физические материалы.
    const auto physics = [&](const char* name, const PhysicsMaterialData& data) {
        const fs::path file = fs::path("physics") / (std::string(name) + std::string(kPhysicsMaterialFileExtension));
        REQUIRE(writePhysicsMaterialFile(kShowcase / file, data));

        return generator.add(file);
    };
    assets.ice = physics("Ice", {.friction = 0.02f, .frictionCombine = PhysicsCombine::Minimum});
    assets.bouncy = physics("Bouncy", {.restitution = 0.9f, .restitutionCombine = PhysicsCombine::Maximum});

    // Эффекты.
    const auto effect = [&](const char* name, const ParticleEffectData& data) {
        const fs::path file = fs::path("effects") / (std::string(name) + std::string(kParticleEffectFileExtension));
        REQUIRE(writeParticleEffectFile(kShowcase / file, data));

        return generator.add(file);
    };
    assets.flames = effect("Flames", flames(assets.flameMaterial));
    assets.smoke = effect("Smoke", smoke());
    assets.embers = effect("Embers", embers());
    assets.portalSparks = effect("PortalSparks", portalSparks());
    assets.rain = effect("Rain", rain(effect("Splash", splash())));

    // Меш пруда - вложенный ресурс модели: модель читается и раздаёт ID.
    const ResourceId pondModel = generator.add(fs::path("models") / "Pond.gltf");
    {
        Scene probe{services};
        probe.createRoot<Node3D>("Probe");
        REQUIRE(probe.instantiate(Ref<Prefab>{pondModel}, *probe.root()));
    }
    for (const auto& [key, id] : project->resources().subresources(pondModel)) {
        if (key.starts_with("mesh:")) {
            assets.pondMesh = id;
        }
    }
    REQUIRE(assets.pondMesh != 0);

    // Переводы.
    std::vector<Ref<TranslationData>> translations;
    for (const char* language : {"en", "ru"}) {
        TranslationData translation{.language = language, .texts = {}};
        for (const Text& text : kTexts) {
            translation.texts.push_back(
                {.key = text.key, .text = std::string_view(language) == "en" ? text.en : text.ru}
            );
        }
        const fs::path file = fs::path("translations")
                              / (std::string(language) + std::string(kTranslationFileExtension));
        REQUIRE(writeTranslationFile(kShowcase / file, translation));
        translations.push_back({generator.add(file)});
    }

    // Префаб ящика.
    {
        Scene prefab{services};
        Node3D& root = prefab.createRoot<Node3D>("Crate");
        auto& renderer = root.addComponent<MeshRenderer>();
        renderer.setMesh({builtin::kCubeMesh});
        renderer.setMaterials({{assets.crateMaterial}});
        root.addComponent<RigidBody>();
        root.addComponent<BoxCollider>();
        root.addComponent<Interactable>().setPrompt("showcase.prompt.pickUp");
        generator.script(root, "Carriable");
        const fs::path file = fs::path("prefabs") / (std::string("Crate") + std::string(kPrefabFileExtension));
        REQUIRE(serializer.save(prefab, kShowcase / file));
        assets.crate = generator.add(file);
    }

    // Сцены ссылаются друг на друга: сначала пустые файлы ради ID.
    for (const char* file : {kMenuScene, kVillageScene, kWorkshopScene, kCaveScene}) {
        Scene empty{services};
        empty.createRoot<Node>("Empty");
        REQUIRE(serializer.save(empty, kShowcase / file));
    }
    assets.menu = generator.add(kMenuScene);
    assets.village = generator.add(kVillageScene);
    assets.workshop = generator.add(kWorkshopScene);
    assets.cave = generator.add(kCaveScene);
    writePauseMenu(generator);

    const auto build = [&](const char* file, void (*make)(const Generator&, Scene&)) {
        Scene scene{services};
        make(generator, scene);
        REQUIRE(serializer.save(scene, kShowcase / file));
    };
    build(kVillageScene, buildVillage);
    build(kWorkshopScene, buildWorkshop);
    build(kCaveScene, buildCave);
    build(kMenuScene, buildMenu);

    auto& general = project->settings().get<GeneralSettings>();
    general.gameName = "Yqlora Showcase";
    general.startupScene = {assets.menu};
    general.translations = translations;
    auto& buildSettings = project->settings().get<BuildSettings>();
    buildSettings.scenes = {{assets.village}, {assets.workshop}, {assets.cave}};
    REQUIRE(project->settings().save(general));
    REQUIRE(project->settings().save(buildSettings));
    REQUIRE(project->save());
    services.setProject(nullptr);
}

TEST_CASE("Showcase: Play in the menu opens the village, its portals the cave and the workshop, and back")
{
    Showcase showcase;
    REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(kMenuScene)}));
    showcase.run(0.1f);
    auto* play = findInLevel<Button>(showcase, "Canvas/Center/Column/Play");
    REQUIRE(play);
    play->onPressed.emit();
    REQUIRE(waitForLevel(showcase, "Village"));

    // Портал: игрок входит в его ворота - затемнение и загрузка.
    const auto walkInto = [&](const char* gate) {
        auto* player = findInLevel<Node3D>(showcase, "Player");
        auto* target = findInLevel<Node3D>(showcase, gate);
        REQUIRE(player);
        REQUIRE(target);
        player->setWorldPosition(target->worldPosition() + Vec3(0.0f, 0.1f, 0.0f));
    };
    showcase.run(0.5f);
    walkInto("Portal/Gate");
    REQUIRE(waitForLevel(showcase, "Cave"));
    showcase.run(0.5f);
    walkInto("Portal/Gate");
    REQUIRE(waitForLevel(showcase, "Village"));
    showcase.run(0.5f);
    walkInto("Workshop Door/Portal/Gate");
    REQUIRE(waitForLevel(showcase, "Workshop"));
}

TEST_CASE("Showcase: in the village the player stands, coins are picked, the fire burns, lava hurts")
{
    Showcase showcase;
    REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(kVillageScene)}));
    auto* platform = findInLevel<Node3D>(showcase, "Platform");
    REQUIRE(platform);
    const Vec3 platformStart = platform->worldPosition();
    showcase.run(2.0f);

    auto* player = findInLevel<Node3D>(showcase, "Player");
    REQUIRE(player);
    CHECK(player->worldPosition().y > -0.2f);
    CHECK(player->worldPosition().y < 0.5f);
    auto* crate = findInLevel<Node3D>(showcase, "Crate 4");
    REQUIRE(crate);
    CHECK(crate->worldPosition().y > 0.3f);
    for (const char* emitter : {"Campfire/Flames", "Campfire/Smoke", "Campfire/Embers", "Portal/Swirl"}) {
        CAPTURE(emitter);
        auto* fire = findInLevel<ParticleEmitter>(showcase, emitter);
        REQUIRE(fire);
        CHECK(fire->particleCount() > 0);
    }
    showcase.run(1.0f);
    CHECK(glm::length(platform->worldPosition() - platformStart) > 0.5f);

    auto* coin = findInLevel<Node3D>(showcase, "Coin 1");
    REQUIRE(coin);
    player->setWorldPosition(coin->worldPosition() - Vec3(0.0f, 1.0f, 0.0f));
    showcase.run(0.3f);
    CHECK(findInLevel<Node3D>(showcase, "Coin 1") == nullptr);
    auto* coins = findInLevel<Label>(showcase, "HUD/Coins");
    REQUIRE(coins);
    CHECK(coins->text().find('1') != std::string::npos);

    auto* health = player->getComponent<Health>();
    auto* lava = findInLevel<Node3D>(showcase, "Lava");
    REQUIRE(health);
    REQUIRE(lava);
    const float before = health->health();
    player->setWorldPosition(lava->worldPosition());
    showcase.run(0.5f);
    CHECK(health->health() < before);
}

TEST_CASE("Showcase: the hut switches to first person, the yard to the top view")
{
    Showcase showcase;
    REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(kVillageScene)}));
    showcase.run(0.5f);
    auto* player = findInLevel<Node3D>(showcase, "Player");
    auto* first = findInLevel<FirstPersonCamera>(showcase, "Player/First Person Rig");
    auto* third = findInLevel<ThirdPersonCamera>(showcase, "Third Person Rig");
    auto* top = findInLevel<FollowCamera>(showcase, "Top Down Rig");
    auto* hut = findInLevel<Node3D>(showcase, "Hut");
    auto* yard = findInLevel<Node3D>(showcase, "Yard");
    REQUIRE(player);
    REQUIRE(first);
    REQUIRE(third);
    REQUIRE(top);
    REQUIRE(hut);
    REQUIRE(yard);
    CHECK(third->priority() > first->priority());

    player->setWorldPosition(hut->worldPosition() + Vec3(0.0f, 0.1f, 0.0f));
    showcase.run(0.3f);
    CHECK(first->priority() > third->priority());
    player->setWorldPosition(yard->worldPosition() + Vec3(0.0f, 0.1f, 0.0f));
    showcase.run(0.3f);
    CHECK(top->priority() > third->priority());
    CHECK(top->priority() > first->priority());
    player->setWorldPosition({0.0f, 0.1f, 6.0f});
    showcase.run(0.3f);
    CHECK(third->priority() > top->priority());
}

TEST_CASE("Showcase: the workshop's rope hangs, the spring holds, the balls bounce, the ice crate slides")
{
    Showcase showcase;
    REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(kWorkshopScene)}));
    auto* ball = findInLevel<Node3D>(showcase, "Ball 3");
    auto* sled = findInLevel<Node3D>(showcase, "Ice Crate");
    REQUIRE(ball);
    REQUIRE(sled);
    const Vec3 sledStart = sled->worldPosition();
    float highestAfterFloor = 0.0f;
    bool touched = false;
    for (int i = 0; i < 3 * kFramesPerSecond; ++i) {
        showcase.run(kFrame);
        touched = touched || ball->worldPosition().y < 0.5f;
        if (touched) {
            highestAfterFloor = std::max(highestAfterFloor, ball->worldPosition().y);
        }
    }
    CHECK(touched);
    CHECK(highestAfterFloor > 1.5f);
    CHECK(glm::length(sled->worldPosition() - sledStart) > 2.0f);

    auto* lantern = findInLevel<Node3D>(showcase, "Lantern");
    REQUIRE(lantern);
    CHECK(lantern->worldPosition().y > 0.5f);
    CHECK(lantern->worldPosition().y < 4.5f);
    auto* weight = findInLevel<Node3D>(showcase, "Spring Crate");
    REQUIRE(weight);
    CHECK(weight->worldPosition().y > 2.5f);
}

TEST_CASE("Showcase: a crate is carried and thrown, the lever lifts the gate, the bridge hangs, the snake crawls")
{
    Showcase showcase;
    REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(kWorkshopScene)}));
    showcase.run(1.0f);
    auto* player = findInLevel<Node3D>(showcase, "Player");
    auto* crate = findInLevel<Node3D>(showcase, "Crate 2");
    auto* interactor = findInLevel<Interactor>(showcase, "Player");
    REQUIRE(player);
    REQUIRE(crate);
    REQUIRE(interactor);
    Component* carrier = nullptr;
    for (const auto& component : player->components()) {
        if (component->typeName() == "Carrier") {
            carrier = component.get();
        }
    }
    REQUIRE(carrier);

    // Игрок перед ящиком и смотрит на него сверху: E поднимает его к точке
    // удержания.
    auto* view = findInLevel<ThirdPersonCamera>(showcase, "Third Person Rig");
    REQUIRE(view);
    player->setWorldPosition(crate->worldPosition() + Vec3(0.0f, -0.4f, 1.5f));
    view->setYawPitch(0.0f, -30.0f);
    showcase.run(0.5f);
    CHECK(interactor->current().id == crate->id());
    interactor->interact();
    showcase.run(0.5f);
    CHECK(crate->worldPosition().y > 1.0f);
    // Бросок: ящик улетает вперёд и падает.
    const Vec3 held = crate->worldPosition();
    CHECK(callMethod(*carrier, "throwHeld", {}, showcase.registry).called);
    showcase.run(0.3f);
    CHECK(glm::length(crate->worldPosition() - held) > 1.5f);

    auto* lever = findInLevel<Interactable>(showcase, "Lever");
    auto* portcullis = findInLevel<Node3D>(showcase, "Portcullis");
    REQUIRE(lever);
    REQUIRE(portcullis);
    const float closed = portcullis->worldPosition().y;
    lever->onInteract.emit(NodeRef{player->id()});
    showcase.run(2.0f);
    CHECK(portcullis->worldPosition().y > closed + 1.5f);

    // Мост провисает, но держится за столбы.
    auto* bridge = findInLevel<Node3D>(showcase, "Chain Bridge");
    REQUIRE(bridge);
    REQUIRE(!bridge->children().empty());
    const auto* middle = dynamic_cast<const Node3D*>(bridge->children()[bridge->children().size() / 2].get());
    REQUIRE(middle);
    CHECK(middle->worldPosition().y < 2.45f);
    CHECK(middle->worldPosition().y > 0.5f);

    auto* snake = findInLevel<Node3D>(showcase, "Snake");
    auto* tower = findInLevel<Node3D>(showcase, "Glued Crate 3");
    REQUIRE(snake);
    REQUIRE(tower);
    const Vec3 snakeStart = snake->worldPosition();
    showcase.run(3.0f);
    CHECK(glm::length(snake->worldPosition() - snakeStart) > 0.2f);
    CHECK(tower->worldPosition().y > 2.3f);
}

TEST_CASE("Showcase: rain in the cave hits the floor and splashes, the pond is there")
{
    Showcase showcase;
    REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(kCaveScene)}));
    showcase.run(3.0f);
    auto* rain = findInLevel<ParticleEmitter>(showcase, "Rain");
    REQUIRE(rain);
    CHECK(rain->particleCount() > 100);
    std::size_t splashes = 0;
    for (const auto& sub : rain->subParticles()) {
        splashes += sub.simulation->particles().size();
    }
    CHECK(splashes > 0);
    CHECK(findInLevel<MeshRenderer>(showcase, "Pond") != nullptr);
}

TEST_CASE("Showcase: the game package holds every scene, effect, shader and translation, nothing is missing")
{
    Showcase showcase;
    const PackageContents contents = collectPackageFiles(
        showcase.services.resources(),
        *showcase.project,
        showcase.registry
    );
    for (const std::string& error : contents.errors) {
        MESSAGE(error);
    }
    CHECK(contents.errors.empty());
    for (const char* file :
         {kMenuScene,
          kVillageScene,
          kWorkshopScene,
          kCaveScene,
          "effects/Flames.yparticles",
          "shaders/Water.yshader",
          "textures/Flames.png",
          "translations/ru.ytr",
          "ui/PauseMenu.yprefab"}) {
        CAPTURE(file);
        CHECK(std::ranges::find(contents.files, showcase.id(file)) != contents.files.end());
    }
}

namespace {

// Снимок кадра сцены game через её камеру в PNG file; false - нет OpenGL.
bool snapshot(Scene& game, const fs::path& file)
{
    constexpr int kWidth = 960;
    constexpr int kHeight = 540;
    constexpr int kRgba = 4;
    if (!isBuilt(GraphicsApi::OpenGL) || !platform::initialize()) {
        return false;
    }
    bool written = false;
    {
        prepareWindowForApi(GraphicsApi::OpenGL);
        Window window(
            WindowDesc{
                .title = "showcase",
                .width = kWidth,
                .height = kHeight,
                .resizable = false,
                .visible = false,
                .api = GraphicsApi::OpenGL,
            }
        );
        Renderer renderer(GraphicsApi::OpenGL, createDevice(GraphicsApi::OpenGL, window), nullptr);
        auto target = renderer.createRenderTarget(kWidth, kHeight);
        // Два кадра: первый готовит таблицы атмосферы и свет неба.
        for (int i = 0; i < 2; ++i) {
            game.updateTransforms();
            const FrameData frame = extractFrame(game, static_cast<float>(kWidth) / static_cast<float>(kHeight));
            renderer.render(frame, *target);
        }
        const std::vector<std::byte> pixels = renderer.device().readPixels(target->color());
        std::vector<char> png;
        const auto append = [](void* context, void* data, int size) {
            auto& bytes = *static_cast<std::vector<char>*>(context);
            bytes.insert(bytes.end(), static_cast<char*>(data), static_cast<char*>(data) + size);
        };
        if (stbi_write_png_to_func(append, &png, kWidth, kHeight, kRgba, pixels.data(), kWidth * kRgba) != 0) {
            std::ofstream out(file, std::ios::binary);
            out.write(png.data(), static_cast<std::streamsize>(png.size()));
            written = static_cast<bool>(out);
        }
    }
    platform::shutdown();

    return written;
}

} // namespace

// Снимки сцен примера для глаз (по умолчанию пропущен): /tmp/showcase-*.png.
TEST_CASE("Showcase: snapshots" * doctest::skip())
{
    for (const char* scene : {kVillageScene, kWorkshopScene, kCaveScene}) {
        Showcase showcase;
        REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(scene)}));
        showcase.run(2.0f);
        const fs::path file = fs::temp_directory_path() / ("showcase-" + fs::path(scene).stem().string() + ".png");
        if (snapshot(showcase.game, file)) {
            MESSAGE("written " << file.string());
        }
    }
}

#endif
