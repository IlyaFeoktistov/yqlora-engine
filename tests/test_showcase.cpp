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

#include <yqlora/ai/AiSettings.hpp>
#include <yqlora/ai/BehaviorAgent.hpp>
#include <yqlora/ai/BehaviorLeaves.hpp>
#include <yqlora/ai/BehaviorNodes.hpp>
#include <yqlora/ai/BehaviorTreeFile.hpp>
#include <yqlora/ai/Perceivable.hpp>
#include <yqlora/ai/Perception.hpp>
#include <yqlora/animation/AnimationFile.hpp>
#include <yqlora/animation/AnimationPlayer.hpp>
#include <yqlora/animation/CharacterAnimator.hpp>
#include <yqlora/animation/InverseKinematics.hpp>
#include <yqlora/animation/Ragdoll.hpp>
#include <yqlora/audio/AcousticProbeData.hpp>
#include <yqlora/audio/AcousticProbes.hpp>
#include <yqlora/audio/AcousticScene.hpp>
#include <yqlora/audio/Acoustics.hpp>
#include <yqlora/audio/AmbientZone.hpp>
#include <yqlora/audio/AudioListener.hpp>
#include <yqlora/audio/AudioRuntime.hpp>
#include <yqlora/audio/AudioSettings.hpp>
#include <yqlora/audio/AudioSource.hpp>
#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/audio/FootstepSounds.hpp>
#include <yqlora/audio/ImpactSound.hpp>
#include <yqlora/audio/ProbeBake.hpp>
#include <yqlora/audio/ReverbZone.hpp>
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
#include <yqlora/editor/ClothEditing.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/ImpostorBaking.hpp>
#include <yqlora/editor/NewScene.hpp>
#include <yqlora/editor/RopeBuilder.hpp>
#include <yqlora/editor/TerrainBrushes.hpp>
#include <yqlora/editor/TerrainErosion.hpp>
#include <yqlora/editor/VehicleBuilder.hpp>
#include <yqlora/foliage/Foliage.hpp>
#include <yqlora/foliage/FoliageFile.hpp>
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
#include <yqlora/gameplay/VehicleController.hpp>
#include <yqlora/i18n/Translation.hpp>
#include <yqlora/i18n/TranslationFile.hpp>
#include <yqlora/import/ImportLoaders.hpp>
#include <yqlora/import/NavigationBake.hpp>
#include <yqlora/import/PackageBuild.hpp>
#include <yqlora/import/TerrainFileWriter.hpp>
#include <yqlora/import/TextureImport.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputContext.hpp>
#include <yqlora/input/InputSettings.hpp>
#include <yqlora/material/MaterialData.hpp>
#include <yqlora/material/MaterialFile.hpp>
#include <yqlora/model/ModelData.hpp>
#include <yqlora/navigation/NavigationAgent.hpp>
#include <yqlora/navigation/NavigationLink3D.hpp>
#include <yqlora/navigation/NavigationMeshData.hpp>
#include <yqlora/navigation/NavigationObstacle.hpp>
#include <yqlora/navigation/NavigationRegion3D.hpp>
#include <yqlora/navigation/NavigationSettings.hpp>
#include <yqlora/navigation/NavigationSurface.hpp>
#include <yqlora/navigation/NavigationWorld.hpp>
#include <yqlora/noise/NoiseFile.hpp>
#include <yqlora/noise/NoiseTexture.hpp>
#include <yqlora/particles/ParticleEffectFile.hpp>
#include <yqlora/particles/ParticleEmitter.hpp>
#include <yqlora/particles/ParticleModules.hpp>
#include <yqlora/particles/ParticleSimulation.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/CapsuleCollider.hpp>
#include <yqlora/physics/CharacterController.hpp>
#include <yqlora/physics/Cloth.hpp>
#include <yqlora/physics/ConvexCollider.hpp>
#include <yqlora/physics/CylinderCollider.hpp>
#include <yqlora/physics/Joint.hpp>
#include <yqlora/physics/MeshCollider.hpp>
#include <yqlora/physics/PhysicsChain.hpp>
#include <yqlora/physics/PhysicsMaterialFile.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/physics/Rope.hpp>
#include <yqlora/physics/SphereCollider.hpp>
#include <yqlora/physics/Vehicle.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/platform/Platform.hpp>
#include <yqlora/platform/Window.hpp>
#include <yqlora/project/BuildSettings.hpp>
#include <yqlora/project/GeneralSettings.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/reflection/ObjectAccess.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/render/Decal.hpp>
#include <yqlora/render/DecalSystem.hpp>
#include <yqlora/render/DirectionalLight3D.hpp>
#include <yqlora/render/Environment.hpp>
#include <yqlora/render/FogVolume.hpp>
#include <yqlora/render/FrameBuilder.hpp>
#include <yqlora/render/GiVolume.hpp>
#include <yqlora/render/GraphicsBackend.hpp>
#include <yqlora/render/ImpostorData.hpp>
#include <yqlora/render/Light3D.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/render/PointLight3D.hpp>
#include <yqlora/render/PostProcessSystem.hpp>
#include <yqlora/render/PostProcessVolume.hpp>
#include <yqlora/render/PrimitiveMeshes.hpp>
#include <yqlora/render/Renderer.hpp>
#include <yqlora/render/SpotLight3D.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/resource/ResourceDatabase.hpp>
#include <yqlora/scene/LayerSettings.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Prefab.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneRequests.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/scripting/GameModule.hpp>
#include <yqlora/splines/Spline.hpp>
#include <yqlora/splines/SplineMesh.hpp>
#include <yqlora/splines/SplineScatter.hpp>
#include <yqlora/terrain/Terrain.hpp>
#include <yqlora/terrain/TerrainCollider.hpp>
#include <yqlora/terrain/TerrainData.hpp>
#include <yqlora/terrain/TerrainEditing.hpp>
#include <yqlora/terrain/TerrainLayerData.hpp>
#include <yqlora/terrain/TerrainLayerFile.hpp>
#include <yqlora/ui/BoxContainer.hpp>
#include <yqlora/ui/Button.hpp>
#include <yqlora/ui/Center.hpp>
#include <yqlora/ui/InteractionPrompt.hpp>
#include <yqlora/ui/Label.hpp>
#include <yqlora/ui/MenuActions.hpp>
#include <yqlora/ui/Panel.hpp>
#include <yqlora/ui/ProgressBar.hpp>
#include <yqlora/ui/UiCanvas.hpp>
#include <yqlora/ui/UiInputSystem.hpp>
#include <yqlora/ui/UiSystem.hpp>
#include <yqlora/wind/WindSystem.hpp>
#include <yqlora/wind/WindZone.hpp>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <stb_image_write.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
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
constexpr const char* kWorldScene = "scenes/World.yscene";
constexpr const char* kSunsetScene = "scenes/Sunset.yscene";
constexpr const char* kGladeScene = "scenes/Glade.yscene";
constexpr const char* kGladeProbes = "scenes/Glade.yprobes";
constexpr const char* kPathsMap = "scenes/Paths Navigation.ynavmesh";
constexpr const char* kStrategyScene = "scenes/Strategy.yscene";
// Кварталы общего мира: середины их узлов. Узлы кварталов - дети корня без
// поворота, поэтому точка квартала в мире - середина плюс точка (worldOf).
constexpr Vec3 kVillageAt{0.0f, 0.0f, 0.0f};
constexpr Vec3 kWorkshopAt{-60.0f, 0.0f, 0.0f};
constexpr Vec3 kPathsAt{60.0f, 0.0f, 0.0f};
constexpr Vec3 kLooksAt{0.0f, 0.0f, -60.0f};
constexpr Vec3 kRailsAt{-60.0f, 0.0f, -60.0f};
constexpr Vec3 kRangeAt{60.0f, 0.0f, -60.0f};
constexpr Vec3 kYardAt{-60.0f, 0.0f, 60.0f};
constexpr Vec3 kAiYardAt{60.0f, 0.0f, 60.0f};
constexpr Vec3 kHillsAt{0.0f, 0.0f, 70.0f};
// За кольцом поезда на западе: поляна среди леса.
constexpr Vec3 kForestAt{-125.0f, 0.0f, 55.0f};
// За кольцом поезда на востоке: луг с ветром и столбы с шумом.
constexpr Vec3 kWindAt{125.0f, 0.0f, 55.0f};
// За кольцом поезда на северо-востоке, в долине среди гор: полигон и
// гоночная трасса. Дорога из деревни проходит между галереей видов и тиром.
constexpr Vec3 kMotorAt{100.0f, 0.0f, -160.0f};
// Площадки кварталов (полы под ними), метры по X и Z.
constexpr Vec3 kVillageArea{64.0f, 0.0f, 64.0f};
constexpr Vec3 kSmallArea{40.0f, 0.0f, 40.0f};
constexpr Vec3 kLooksArea{60.0f, 0.0f, 30.0f};
constexpr Vec3 kHillsArea{60.0f, 0.0f, 56.0f};
constexpr Vec3 kMotorArea{140.0f, 0.0f, 70.0f};
// Контекст машины выше контекста игрока; водитель выходит слева от машины
// на столько метров.
constexpr int kDrivingContextPriority = 10;
constexpr float kExitSide = 2.2f;
// Квартал мира: узел name с серединой at, площадка size, табличка sign у
// входа со стороны деревни (пусто - без неё); wild - пол квартала - сама
// земля, на ней растёт трава, иначе - своя площадка без травы. Из этой
// таблицы - и узлы, и ровная земля ландшафта под площадками, и дороги к ним
// из деревни.
struct WorldArea {
    const char* name;
    Vec3 at;
    Vec3 size;
    const char* sign;
    bool wild = false;
};

constexpr WorldArea kWorldAreas[] = {
    {"Village", kVillageAt, kVillageArea, ""},
    {"Workshop", kWorkshopAt, kSmallArea, "showcase.sign.workshop"},
    {"Paths", kPathsAt, kSmallArea, "showcase.sign.paths"},
    {"Looks", kLooksAt, kLooksArea, "showcase.sign.looks"},
    {"Rails", kRailsAt, kSmallArea, "showcase.sign.rails"},
    {"Range", kRangeAt, kSmallArea, "showcase.sign.range"},
    {"Yard", kYardAt, kSmallArea, "showcase.sign.yard"},
    {"AI Yard", kAiYardAt, kSmallArea, "showcase.sign.aiYard"},
    {"Hills", kHillsAt, kHillsArea, "showcase.sign.hills", true},
    {"Forest", kForestAt, kSmallArea, "showcase.sign.forest", true},
    {"Wind", kWindAt, kSmallArea, "showcase.sign.wind", true},
    {"Motor", kMotorAt, kMotorArea, "showcase.sign.motor"},
};
// Земля между кварталами чуть ниже их полов: полы не мерцают в ней.
constexpr float kGroundBelowFloors = 0.02f;
// Узлы мира, у которых встаёт игрок, вернувшись из отдельной сцены.
constexpr const char* kFromSunset = "From Sunset";
constexpr const char* kFromGlade = "From Glade";
constexpr const char* kFromStrategy = "From Strategy";
constexpr const char* kAiYardMap = "scenes/AI Yard Navigation.ynavmesh";
constexpr const char* kGuardTree = "ai/Guard.ybehavior";
constexpr const char* kFollowerTree = "ai/Follower.ybehavior";
constexpr const char* kStrategyMap = "scenes/Strategy Navigation.ynavmesh";
constexpr int kStrategyUnits = 12;
// Область навигации витрины: болото, его обходят.
constexpr const char* kSwampArea = "Swamp";
constexpr const char* kFighterRingMap = "scenes/Fighter Ring Navigation.ynavmesh";
constexpr const char* kFighterTree = "ai/Ring Fighter.ybehavior";
// Фракции витрины: у игрока, бойца ринга, стражников, кроликов и морковки.
constexpr const char* kPlayerFaction = "Player";
constexpr const char* kFighterFaction = "Fighters";
constexpr const char* kGuardFaction = "Guards";
constexpr const char* kFollowerFaction = "Followers";
constexpr const char* kFoodFaction = "Food";
constexpr float kSwampCost = 5.0f;
constexpr const char* kDummyModel = "models/Dummy.glb";
constexpr const char* kArmsModel = "models/Arms.glb";
// Лестница двора: ступени (подъём и глубина), площадка наверху.
constexpr int kYardStairSteps = 10;
constexpr float kYardStairRise = 0.15f;
constexpr float kYardStairTread = 0.4f;
constexpr float kYardStairStart = 10.0f;
constexpr float kYardStairLanding = 1.2f;
constexpr float kYardStairTop = kYardStairRise * kYardStairSteps;
// Слои витрины: тело игрока (не видно от первого лица) и руки от первого
// лица (их рисует только своя камера, поверх мира).
constexpr int kPlayerBodyLayer = 1;
constexpr int kArmsLayer = 2;
constexpr LayerMask kPlayerBodyMask = LayerMask{1} << kPlayerBodyLayer;
constexpr LayerMask kArmsMask = LayerMask{1} << kArmsLayer;
constexpr const char* kPlayerGroup = "player";
constexpr float kFrame = 1.0f / 60.0f;
constexpr int kFramesPerSecond = 60;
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
    {"showcase.hint.firstPerson",
     "Inside the hut the view is first person; it is darker here, the light of the door bounces off the walls",
     "В хижине вид от первого лица; здесь темнее, свет из двери отражается от стен"},
    {"showcase.hint.topDown", "In the yard the camera looks from above", "Во дворе камера смотрит сверху"},
    {"showcase.hint.portal", "The portal leads to the rainy sunset", "Портал ведёт к закату под дождём"},
    {"showcase.sign.workshop",
     "The workshop: physics, carrying and boxing rings",
     "Мастерская: физика, переноска и ринги"},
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
    {"showcase.hint.sunset",
     "Rain splashes on the rocks and rustles all around. A storm far away: the flash first, the thunder a second later "
     "and dull - sound is slower than light, air eats the highs",
     "Дождь разбивается о камни и шумит вокруг. Гроза вдали: сначала вспышка, гром через секунду и глухой - звук "
     "медленнее света, воздух съедает высокие"},
    {"showcase.hint.back", "The portal back to the village", "Портал обратно в деревню"},
    {"showcase.hint.sunsetLook",
     "Sunset under rain: on the side of the low sun the clouds glow orange, on the other they are dark blue. Look at "
     "the "
     "sun - flares and drops on the lens light up; the searchlight cone is seen in the haze of rain",
     "Закат под дождём: со стороны низкого солнца облака рыжие, с другой - тёмно-синие. Посмотрите на солнце - "
     "загораются блики и капли на объективе; в дымке дождя виден конус прожектора"},
    {"showcase.sign.looks", "The gallery of looks", "Галерея вида кадра"},
    {"showcase.sign.range", "The shooting range: decals", "Тир: декали"},
    {"showcase.sign.rails", "The rails: splines", "Рельсы: сплайны"},
    {"showcase.hint.rails",
     "The rails: the train rides a closed spline round the whole world and stops at its four stations; the bed "
     "under it is a cube laid along the curve",
     "Рельсы: поезд едет по замкнутому сплайну вокруг всего мира и стоит на четырёх станциях; полотно под ним - "
     "куб, уложенный вдоль кривой"},
    {"showcase.hint.railsFence",
     "The fence posts are placed along a spline at a step, a little out of line on purpose",
     "Столбы забора расставлены вдоль сплайна с шагом, нарочно чуть вразнобой"},
    {"showcase.hint.railsDolly",
     "Walk along the fence: the camera rides its own rail beside you, like a camera dolly",
     "Пройдите вдоль забора: камера едет по своему рельсу рядом, как тележка оператора"},
    {"showcase.hint.railsWire",
     "Sparks run along the whole wire: the particles are born along its spline",
     "Искры бегут по всему проводу: частицы рождаются вдоль его сплайна"},
    {"showcase.hint.range",
     "The shooting range: shoot (Fire) - bullet holes stay on the targets and walls and fade after a while; the rings "
     "of the targets are decals too",
     "Тир: стреляйте (Fire) - следы пуль остаются на мишенях и стенах и со временем гаснут; кольца мишеней - тоже "
     "декали"},
    {"showcase.hint.rangeCrates",
     "Shoot a crate: the shot pushes it, and the hole rides along with the crate",
     "Выстрелите в ящик: выстрел толкает его, а след пули едет вместе с ящиком"},
    {"showcase.hint.rangePaint",
     "The paint cannon: balls burst on the wall, and their splashes stay - particles leave decals where they hit",
     "Краскомёт: шарики разбиваются о стену, и их брызги остаются - частицы оставляют декали там, где ударились"},
    {"showcase.hint.rangePuddle",
     "A puddle is a decal: the wet floor is darker and glossy and reflects the sky, and the tiles under the water stay",
     "Лужа - декаль: мокрый пол темнее и блестит, отражая небо, а клетки под водой остаются"},
    {"showcase.hint.looks",
     "The gallery of looks: walk into a booth - a post-processing volume changes the picture inside it",
     "Галерея вида кадра: войдите в будку - объём постобработки меняет картинку внутри неё"},
    {"showcase.hint.lookOcclusion",
     "Ambient occlusion twice as strong as usual: corners, creases and the floor under the crates are darker, so they "
     "stand instead of floating",
     "Затенение окружением вдвое сильнее обычного: углы, складки и пол под ящиками темнее, поэтому они стоят, а не "
     "парят"},
    {"showcase.hint.lookFocus",
     "Depth of field focused on you: the columns behind are blurred as by a real lens",
     "Глубина резкости с фокусом на вас: столбы позади размыты, как настоящим объективом"},
    {"showcase.hint.lookToon",
     "A cartoon look: Toon materials light in bands, the whole frame gets outlines",
     "Мультяшный вид: материалы Toon освещаются полосами, у всего кадра контур"},
    {"showcase.hint.lookRetro",
     "Retro: big pixels and five values per colour",
     "Ретро: крупные пиксели и пять значений на цвет"},
    {"showcase.hint.lookNoir",
     "Noir: no colour, hard contrast, dark edges, film grain and colour fringes of the lens",
     "Нуар: без цвета, жёсткий контраст, тёмные края, зерно плёнки и цветная кайма объектива"},
    {"showcase.hint.lookFog",
     "Fog in a closed room: the cone of the lamp is seen in the air, the fog drifts",
     "Туман в закрытой комнате: конус лампы виден в воздухе, туман клубится"},
    {"showcase.hint.lookLight",
     "No lamp here: sunlight through the gap in the roof bounces off the floor and the red wall and lights the whole "
     "room, tinting it red",
     "Ламп здесь нет: солнце через щель в крыше отражается от пола и красной стены и освещает всю комнату, "
     "подкрашивая её красным"},
    {"showcase.hint.mist",
     "Morning mist in the hollow of the pool: a fog volume, it billows in the wind",
     "Утренний туман в яме бассейна: объём тумана, он клубится на ветру"},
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
    {"showcase.sign.aiYard",
     "The AI yard: stealth past guards and dummies that follow a carrot",
     "Двор ИИ: стелс мимо стражников и манекены, которые идут за морковкой"},
    {"showcase.hint.stealth",
     "Stealth: reach the treasure past the guards. Crouch (C) behind low crates - they do not see you; running is "
     "heard "
     "further than walking; throw a stone (E - pick up, left mouse button - throw) and a guard goes where it fell; "
     "left "
     "mouse button - punch. A guard who loses you searches the place where he saw you last",
     "Стелс: доберитесь до сокровища мимо стражников. Присядьте (C) за низким ящиком - вас не видно; бег слышно дальше "
     "ходьбы; бросьте камень (E - поднять, левая кнопка мыши - бросить), и стражник пойдёт туда, где он упал; левая "
     "кнопка "
     "мыши - удар. Потерявший вас стражник обыскивает место, где видел вас последний раз"},
    {"showcase.hint.vault", "The treasure: you made it", "Сокровище: вы добрались"},
    {"showcase.hint.carrot",
     "Carrot: pick it up (E) - the dummies notice it in your hands and follow you around each other, the crate and the "
     "swamp, and up the ladder onto the ledge. Put it down - they lose interest",
     "Морковка: поднимите её (E) - манекены замечают её у вас в руках и идут следом, обходя друг друга, ящик и болото, "
     "и "
     "по лестнице на уступ. Положите - им станет неинтересно"},
    {"showcase.hint.fighter",
     "Ring with a fighter: a dummy driven by a behaviour tree keeps to the ring, comes at you and punches back; both "
     "have health. Lose - you start over, win - it falls from the last punch and comes back",
     "Ринг с бойцом: манекен, которого ведёт дерево поведения, не уходит с ринга, идёт на вас и бьёт в ответ; у обоих "
     "здоровье. Проиграли - начинаете заново, победили - он падает от последнего удара и возвращается"},
    {"showcase.hint.boxing",
     "Boxing ring: first person, your arms are drawn by a second camera over the world. Left mouse button - jab, "
     "right - cross",
     "Боксёрский ринг: вид от первого лица, руки рисует вторая камера поверх мира. Левая кнопка мыши - прямой "
     "левой, правая - правой"},
    {"showcase.hint.snake",
     "A snake: a body chain bent by muscles crawls by grip",
     "Змея: цепь тел, которую гнут мышцы, ползёт за счёт сцепления"},
    {"showcase.hint.shapes",
     "Barrels are cylinder colliders, the rock is a convex one",
     "У бочек цилиндрические коллайдеры, у камня - выпуклый"},
    {"showcase.hint.gladePortal", "The portal leads to the sound glade", "Портал ведёт на звуковую поляну"},
    {"showcase.sign.yard", "The animation yard", "Двор анимации"},
    {"showcase.sign.hills", "The hills: terrain", "Холмы: ландшафт"},
    {"showcase.hint.hills",
     "The whole world stands on one terrain: flat under the quarters and roads, hills between them, mountains at the "
     "edge",
     "Весь мир стоит на одном ландшафте: ровно под кварталами и дорогами, холмы между ними, горы по краю"},
    {"showcase.hint.terraces",
     "Terraces: the brush splits a hill into flat steps; rock shows on the steep risers",
     "Террасы: кисть делит холм на ровные ступени; на крутых подъёмах проступает камень"},
    {"showcase.hint.erosion",
     "Water erosion: rain drops ran down the peak and cut gullies; snow lies above 9 m",
     "Размыв водой: капли дождя стекли с вершины и прорезали промоины; выше 9 м лежит снег"},
    {"showcase.hint.scree",
     "Scree: loose ground slid off the cliff until no slope was steeper than 34 degrees",
     "Осыпь: рыхлая земля сползла с обрыва, пока склон не стал не круче 34 градусов"},
    {"showcase.hint.layers",
     "Layers by rules: rock on slopes steeper than 30 degrees, snow up high, dirt on the roads, grass elsewhere",
     "Слои по правилам: камень на склонах круче 30 градусов, снег наверху, грунт на дорогах, остальное - трава"},
    {"showcase.hint.cave",
     "A cave of blockout shapes under the hill: the terrain has a hole where its meshes pass through the ground",
     "Пещера из фигур блокаута под холмом: в ландшафте дыра там, где её меши проходят сквозь землю"},
    {"showcase.sign.forest", "The forest: vegetation", "Лес: растительность"},
    {"showcase.hint.forest",
     "Thousands of trees and bushes between the quarters come from one foliage file: they are drawn as instances "
     "by mesh and material, not as nodes, and their trunks are a few compound bodies - you cannot walk through them",
     "Тысячи деревьев и кустов между кварталами - из одного файла растительности: они рисуются экземплярами по мешу "
     "и материалу, а не узлами, а их стволы - несколько составных тел: сквозь них не пройти"},
    {"showcase.hint.forestDistance",
     "Look at the far slopes: a near tree is detailed, farther it is simpler (levels of detail made on import), and "
     "far away it is an impostor - a picture of the tree baked from every side",
     "Посмотрите на дальние склоны: вблизи дерево подробное, дальше проще (уровни детализации, сделанные при "
     "импорте), а вдали это импостер - картинка дерева, запечённая со всех сторон"},
    {"showcase.hint.grass",
     "Grass and flowers are terrain details: they grow by a density map around the camera and melt away in the "
     "distance; there is none on roads and on the floors of the quarters",
     "Трава и цветы - мелочь ландшафта: растут по карте плотности вокруг камеры и тают вдали; на дорогах и на "
     "площадках кварталов их нет"},
    {"showcase.hint.chop",
     "Punch a tree (left mouse button) - it disappears with its trunk: the punch script calls Foliage::remove for "
     "the instance it hit",
     "Ударьте дерево (левая кнопка мыши) - оно пропадёт вместе со стволом: скрипт удара зовёт Foliage::remove для "
     "экземпляра, в который попал"},
    {"showcase.sign.wind", "The meadow: wind, noise and cloth", "Луг: ветер, шумы и ткань"},
    {"showcase.hint.cloth",
     "Cloth and ropes are Jolt soft bodies in the same wind: the flag flaps on its pole and jumps with each blast, the "
     "curtain sways under its bar, a rope sags between two posts and another hangs free. In the editor: select one and "
     "press Simulate, paint pinning with the brush, Gizmos > Physics: cloth shows the particles and the air",
     "Ткань и верёвки - мягкие тела Jolt в том же ветре: флаг полощется на древке и дёргается от каждого взрыва, штора "
     "колышется под перекладиной, одна верёвка провисает между столбами, другая висит свободно. В редакторе: выберите "
     "любую и нажмите \"Симулировать\", закрепление рисуется кистью, Гизмо > Физика: частицы тканей показывает частицы "
     "и воздух"},
    {"showcase.hint.wind",
     "One wind zone blows over the whole world: grass, flowers and tree crowns sway in it, gusts roll over the "
     "meadow as waves, and the wind sound grows with each gust. In the editor: Gizmos > Wind shows the field as arrows",
     "Одна зона ветра дует над всем миром: в ней качаются трава, цветы и кроны деревьев, порывы катятся по лугу "
     "волнами, а звук ветра растёт с каждым порывом. В редакторе: Гизмо > Ветер показывает поле стрелками"},
    {"showcase.hint.blast",
     "A blast of wind every five seconds: a radial zone blows out from the orange mine, the grass lies down in a ring "
     "and rises again. The wind sound reads the same field, so it roars at the same moment",
     "Взрыв ветра раз в пять секунд: радиальная зона дует от оранжевой мины, трава ложится кольцом и встаёт. Звук "
     "ветра читает то же поле, поэтому шумит в тот же миг"},
    {"showcase.hint.draught",
     "A draught between the two beams: a box zone adds its own strong wind to the wind of the world, the grass inside "
     "lies flat in a strip",
     "Сквозняк между двумя балками: зона-коробка добавляет к ветру мира свой сильный, трава внутри ложится полосой"},
    {"showcase.hint.windSmoke",
     "The same smoke from two chimneys: the left one has the Wind module and drifts with the wind, the right one "
     "rises straight",
     "Один и тот же дым из двух труб: у левой модуль Ветер, и её дым сносит ветром, у правой он поднимается прямо"},
    {"showcase.hint.noise",
     "Noise textures: clouds from a shared noise file, stones from cellular noise as a normal map, ridges from "
     "ridged noise. The same noise works in scripts, shaders, the terrain brush and particles",
     "Текстуры шума: облака из общего файла шума, камни из ячеистого шума картой нормалей, хребты из шума Ridged. "
     "Тот же шум работает в скриптах, шейдерах, кисти ландшафта и частицах"},
    {"showcase.sign.paths", "The paths: navigation", "Тропы: навигация"},
    {"showcase.hint.paths",
     "Paths: characters walk a baked navigation map. Blue lines are the map, yellow - their paths",
     "Тропы: персонажи ходят по запечённой карте навигации. Голубые линии - карта, жёлтые - их пути"},
    {"showcase.hint.pathsCorridor",
     "Two groups meet in a narrow corridor and pass each other without pushing",
     "Две группы встречаются в узком коридоре и расходятся, не толкаясь"},
    {"showcase.hint.pathsLedge",
     "Links: up the ladder by climbing, down the other side by a jump",
     "Связи: на уступ - по лестнице, вниз с другой стороны - прыжком"},
    {"showcase.hint.pathsSwamp",
     "The swamp is a costly area: the path goes around it, though walking through is shorter",
     "Болото - дорогая область: путь обходит его, хотя напрямик короче"},
    {"showcase.hint.pathsCrate",
     "The crate is a moving obstacle: pick it up (E), put it in the corridor and watch the paths turn aside",
     "Ящик - подвижное препятствие: поднимите его (E), поставьте в коридор - пути свернут в обход"},
    {"showcase.hint.strategyPortal", "The portal leads to the strategy room", "Портал ведёт в комнату стратегии"},
    {"showcase.hint.strategy",
     "Left mouse button - select units with a frame or a click, right - send them there",
     "Левая кнопка мыши - выделить юнитов рамкой или щелчком, правая - отправить их туда"},
    {"showcase.back", "Back", "Назад"},
    {"showcase.hint.pathsClick",
     "Here you walk by a click: the view from above, click where to go",
     "Здесь ходят по щелчку: вид сверху, щёлкните, куда идти"},
    {"showcase.hint.yard",
     "The animation yard: you are a crash test dummy with bones. Walk, run (Shift), crouch (Ctrl), jump - the "
     "Character Animator picks the animation and blends it",
     "Двор анимации: вы - манекен с костями. Идите, бегите (Shift), приседайте (Ctrl), прыгайте - аниматор "
     "персонажа сам выбирает анимацию и плавно переходит"},
    {"showcase.hint.yardDoor",
     "A door animated by a .yanim file: a turn with smooth tangents and an event that knocks when it closes",
     "Дверь на анимации из файла .yanim: поворот с плавными касательными и событие, которое стучит, когда она "
     "закрывается"},
    {"showcase.hint.yardLift",
     "A lift: a kinematic body moved by an animation carries you - step on it",
     "Лифт: кинематическое тело на анимации везёт вас - встаньте на него"},
    {"showcase.hint.yardLamp",
     "A lamp: the intensity of the light animated by steps",
     "Лампа: яркость света анимирована ступеньками"},
    {"showcase.hint.yardWatcher",
     "Look At IK: the dummy follows your head with its spine, neck and head, within 80 degrees",
     "IK взгляда: манекен провожает вашу голову спиной, шеей и головой, в пределах 80 градусов"},
    {"showcase.hint.yardReacher",
     "Limb IK: the hand reaches for the floating ball, the elbow bends toward its pole",
     "IK конечности: рука тянется к плавающему шару, локоть гнётся к полюсу"},
    {"showcase.hint.yardPuppet",
     "Ragdoll with muscles: the hips follow the animation, the ball knocks the body aside and the muscles bring it "
     "back",
     "Рэгдолл с мышцами: таз идёт за анимацией, шар сбивает тело, а мышцы возвращают его в позу"},
    {"showcase.hint.yardSleeper",
     "Limp ragdoll: no muscles, the dummy falls from the crate and lies as it fell",
     "Обмякший рэгдолл: мышц нет, манекен падает с ящика и лежит, как упал"},
    {"showcase.hint.yardStairs",
     "Foot IK: on the stairs each foot stands on its own step and the hips go down",
     "IK ног: на лестнице каждая стопа стоит на своей ступени, а таз опускается"},
    {"showcase.hint.yardCable",
     "Chain IK: a cable of six links reaches for the ball, no link bends sharper than its limit",
     "IK цепочки: кабель из шести звеньев тянется к шару, ни одно звено не гнётся круче предела"},
    {"showcase.hint.yardRow",
     "Every animation of the dummy model: idle, walk, run, crouch, crouched walk, jump, wave. The last one walks and "
     "waves at once: a layer masked to the shoulder over the walk",
     "Все анимации модели манекена: покой, ходьба, бег, присед, шаг вприсядку, прыжок, взмах. Последний идёт и "
     "машет сразу: слой с маской плеча поверх ходьбы"},
    {"showcase.hint.glade",
     "The sound glade: headphones are best. Wind and birds are ambient zones over the whole glade",
     "Звуковая поляна: лучше в наушниках. Ветер и птицы - зоны фона над всей поляной"},
    {"showcase.hint.steps",
     "Footsteps by surface: grass, wooden planks, stone - the physics material under the feet",
     "Шаги по поверхности: трава, доски, камень - по физическому материалу под ногами"},
    {"showcase.hint.crates",
     "Crates with an impact sound: push or throw them - a harder hit is louder",
     "Ящики со звуком удара: толкните или бросьте - чем сильнее удар, тем громче"},
    {"showcase.hint.pulses",
     "A sound in space: walk around it - left, right, behind; with headphones also above and below",
     "Звук в пространстве: обойдите его - слева, справа, сзади; в наушниках ещё сверху и снизу"},
    {"showcase.hint.speaker",
     "A speaker with a cone: loud in front, quiet behind - walk around it",
     "Динамик с конусом: спереди громко, сзади тихо - обойдите его"},
    {"showcase.hint.doppler",
     "Doppler: the humming ball sounds higher coming closer and lower going away",
     "Допплер: гудящий шар звучит выше, когда летит к вам, и ниже, когда от вас"},
    {"showcase.hint.stream",
     "A stream: an ambient zone with a soft edge - louder as you come near",
     "Ручей: зона фона с мягким краем - громче по мере приближения"},
    {"showcase.hint.walls",
     "A radio behind each wall: wood muffles, stone lets almost nothing through, glass lets more",
     "За каждой стеной радио: дерево глушит, камень почти ничего не пропускает, стекло пропускает больше"},
    {"showcase.hint.house",
     "A wooden house: inside it sounds dry and close, the clock covers the forest - a zone of higher priority. Go out "
     "through the door and behind the wall",
     "Деревянный дом: внутри звук сухой и близкий, часы закрывают лес - зона с большим приоритетом. Выйдите через "
     "дверь и за стену"},
    {"showcase.hint.houseOutside",
     "Behind the wall the radio is dull and quiet; by the door it is clear again",
     "За стеной радио глухое и тихое; у двери снова чистое"},
    {"showcase.hint.soundCave",
     "A stone cave: a long reverb from the rock and an echo zone - press E at the stone to clap. The bell is in the "
     "side tunnel: its sound comes through the opening, not through the rock",
     "Каменная пещера: долгий отзвук от скалы и зона эха - нажмите E у камня, чтобы хлопнуть. Колокол - в боковом "
     "тоннеле: его звук идёт через проход, а не сквозь скалу"},
    {"showcase.hint.pool",
     "A pool: jump in. Under water everything is muffled - a low-pass on the buses from a script",
     "Бассейн: прыгайте. Под водой всё глухо - фильтр на шинах из скрипта"},
    {"showcase.hint.crowd",
     "40 tones, but at most 32 voices: the quietest wait silently and come back without starting over",
     "40 тонов, а голосов не больше 32: самые тихие ждут молча и возвращаются, не начинаясь заново"},
    {"showcase.prompt.pickUp", "Pick up", "Поднять"},
    {"showcase.prompt.clap", "Clap", "Хлопнуть"},
    {"showcase.prompt.lever", "Pull the lever", "Потянуть рычаг"},
    {"showcase.prompt.drive", "Get in", "Сесть за руль"},
    {"showcase.sign.motor", "Vehicles: test ground and race track", "Транспорт: полигон и гоночная трасса"},
    {"showcase.hint.villageCar",
     "A car to drive at once: come up and press E. W - throttle, S - brake and, almost at a stop, reverse, A and D - "
     "steering, Space - handbrake, F - back on the wheels after a roll, E again - get out. The road to the north-east "
     "leads to the test ground and the race track",
     "Машина, чтобы сразу поехать: подойдите и нажмите E. W - газ, S - тормоз, а почти стоя - задний ход, A и D - "
     "руль, пробел - ручник, F - снова на колёса после переворота, E ещё раз - выйти. Дорога на северо-восток ведёт к "
     "полигону и гоночной трассе"},
    {"showcase.hint.motorPick",
     "Pick a vehicle: a car, a truck with two driven rear axles, a motorcycle that balances and leans into turns, a "
     "tank that turns in place on its tracks. All are Vehicle on Jolt with the ready VehicleController. In the "
     "editor: Gizmos > Physics: vehicles shows the wheels (green grips, red slides), the suspension and the contacts",
     "Выберите транспорт: легковая, грузовик с двумя ведущими задними осями, мотоцикл, который держит равновесие и "
     "наклоняется в поворот, танк, который разворачивается на месте на гусеницах. Все - Vehicle на Jolt с готовым "
     "VehicleController. В редакторе: Гизмо > Физика: транспорт показывает колёса (зелёные держат, красные скользят), "
     "подвеску и касания"},
    {"showcase.hint.motorGround",
     "The test ground: a jump with a landing, a kicker, bumps, a washboard and a deck with potholes, cones for a "
     "slalom. Watch the springs compress and rebound, the body roll in turns and pitch under braking",
     "Полигон: трамплин с приземлением, малый трамплин, бугры, стиральная доска и помост с ямами, конусы для слалома. "
     "Смотрите, как пружины сжимаются и отскакивают, кузов кренится в поворотах и клюёт носом при торможении"},
    {"showcase.hint.motorTrack",
     "The race track: cross the start line going east to start a lap; each next crossing shows the lap time and the "
     "best one",
     "Гоночная трасса: пересеките линию старта на восток - круг пошёл; каждое следующее пересечение показывает время "
     "круга и лучшее"},
    {"showcase.lap", "Lap {0:.1f} s, best {1:.1f} s", "Круг {0:.1f} с, лучший {1:.1f} с"},
    {"showcase.lapStart", "Lap started: go round the track", "Круг пошёл: объезжайте трассу"},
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
    {"menu.volume", "Volume", "Громкость"},
    {"menu.headphones", "Headphones (3D sound)", "Наушники (объёмный звук)"},
    {"menu.acoustics", "Sound of places (echo, sound through doors)", "Звук мест (отзвук, звук через двери)"},
    {"bus.Master", "Master volume", "Общая громкость"},
    {"bus.Music", "Music", "Музыка"},
    {"bus.Effects", "Effects", "Эффекты"},
    {"bus.Voice", "Voice", "Голос"},
    {"bus.Interface", "Interface", "Интерфейс"},
};

// --- Генератор ---------------------------------------------------------

// Всё, на что ссылаются сцены.
struct Assets {
    ResourceId menu = 0;
    // Общий мир со всеми кварталами; отдельно - сцены, где меняется всё
    // окружение (дождь на закате, звуковая поляна) или управление (стратегия).
    ResourceId world = 0;
    ResourceId sunset = 0;
    ResourceId glade = 0;
    // Манекен для краш-тестов (tools/make_dummy.py) и его анимации по имени.
    ResourceId dummy = 0;
    std::map<std::string, ResourceId, std::less<>> dummyAnimations;
    // Руки от первого лица (tools/make_arms.py) и их анимации по имени.
    ResourceId arms = 0;
    std::map<std::string, ResourceId, std::less<>> armsAnimations;
    // Анимации реквизита двора (.yanim).
    ResourceId doorSwing = 0;
    ResourceId liftRide = 0;
    ResourceId lampFlicker = 0;
    ResourceId flames = 0;
    ResourceId smoke = 0;
    // Тот же дым без модуля ветра: рядом с обычным видно, что ветер делает.
    ResourceId stillSmoke = 0;
    // Материалы столбов шума: текстура цвета из общего шума, ячейки картой
    // нормалей, хребты.
    ResourceId noiseCloudsMaterial = 0;
    ResourceId noiseStonesMaterial = 0;
    ResourceId noiseRidgesMaterial = 0;
    ResourceId embers = 0;
    ResourceId rain = 0;
    ResourceId portalSparks = 0;
    ResourceId punchImpact = 0;
    // Тир: шарики краски, декали следа пули, колец мишени, брызг краски и лужи.
    ResourceId paintBalls = 0;
    ResourceId bulletHoleMaterial = 0;
    ResourceId targetMaterial = 0;
    ResourceId paintSplatMaterial = 0;
    ResourceId puddleMaterial = 0;
    // Рельсы: столб забора, искры провода.
    ResourceId post = 0;
    ResourceId wireSparks = 0;
    ResourceId coinMaterial = 0;
    ResourceId leatherMaterial = 0;
    ResourceId swampMaterial = 0;
    // Площадки на полу, где можно что-то сделать (ходьба по щелчку).
    ResourceId zoneMaterial = 0;
    // Плафон лампы: погасший и светящийся.
    ResourceId lampOffMaterial = 0;
    ResourceId lampGlowMaterial = 0;
    ResourceId crateMaterial = 0;
    ResourceId waterMaterial = 0;
    // Ткань видна с обеих сторон; верёвка - трубка.
    ResourceId flagCloth = 0;
    ResourceId curtainCloth = 0;
    ResourceId ropeMaterial = 0;
    // Машины: крашеный металл кузовов и резина колёс.
    ResourceId carPaint = 0;
    ResourceId truckPaint = 0;
    ResourceId bikePaint = 0;
    ResourceId tankPaint = 0;
    ResourceId tyre = 0;
    ResourceId flameMaterial = 0;
    ResourceId ice = 0;
    ResourceId bouncy = 0;
    ResourceId crate = 0;
    ResourceId strategy = 0;
    ResourceId carrotMaterial = 0;
    ResourceId stoneMaterial = 0;
    // Повторяющееся в сценах - префабы: портал, монетка, прыгучий мяч, камень.
    ResourceId portal = 0;
    ResourceId coin = 0;
    ResourceId ball = 0;
    ResourceId rock = 0;
    ResourceId pauseMenu = 0;
    // Глобальный узел перехода между сценами (Travel).
    ResourceId travel = 0;
    // Слои ландшафта мира по порядку весов: трава, камень, грунт, снег.
    std::vector<ResourceId> terrainLayers;
    // Растительность (модели рисует tools/showcase_assets.py): деревья -
    // префабы со стволом-коллайдером, куст - сама модель; трава и цветы -
    // мелочь ландшафта, меш и материал из своей модели.
    ResourceId pine = 0;
    ResourceId oak = 0;
    ResourceId bush = 0;
    ResourceId grassMesh = 0;
    ResourceId grassMaterial = 0;
    ResourceId flowersMesh = 0;
    ResourceId flowersMaterial = 0;
    ResourceId pondMesh = 0;
    ResourceId splash = 0;
    // Физические материалы поверхностей: по ним шаги и удары звучат по-разному.
    ResourceId grass = 0;
    ResourceId wood = 0;
    ResourceId stone = 0;
    ResourceId glass = 0;
    // Небо каждой сцены (шейдер Physical со своими облаками) по имени сцены.
    std::map<std::string, ResourceId, std::less<>> skies;
    // Материалы шейдера Toon: красный, синий, жёлтый.
    std::vector<ResourceId> toonMaterials;
    // Звуки витрины по имени файла в sounds/ без расширения.
    std::map<std::string, ResourceId, std::less<>> sounds;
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

    Ref<AudioClipAsset> sound(std::string_view name) const
    {
        const auto found = assets.sounds.find(name);
        REQUIRE(found != assets.sounds.end());

        return {found->second};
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

AnimationKey animationKey(float time, PropertyValue value, CurveTangent tangent = CurveTangent::Auto)
{
    return {.time = time, .value = std::move(value), .tangent = tangent};
}

// Дверь: открывается на 100 градусов, стоит, закрывается и стучит.
AnimationData doorSwing()
{
    AnimationData door;
    door.length = 5.0f;
    door.loop = AnimationLoop::Loop;
    door.tracks.push_back(
        {.node = "",
         .component = "Transform3D",
         .property = "rotation",
         .type = PropertyType::Vector3,
         .keys = {
             animationKey(0.0f, Vec3(0.0f)),
             animationKey(1.2f, Vec3(0.0f, -100.0f, 0.0f)),
             animationKey(2.8f, Vec3(0.0f, -100.0f, 0.0f)),
             animationKey(3.8f, Vec3(0.0f)),
             animationKey(5.0f, Vec3(0.0f)),
         }}
    );
    door.events.push_back({.time = 3.8f, .node = "", .component = "AudioSource", .method = "play"});

    return door;
}

// Лифт: вверх на 3 м, стоит, вниз, стоит.
AnimationData liftRide()
{
    AnimationData lift;
    lift.length = 10.0f;
    lift.loop = AnimationLoop::Loop;
    lift.tracks.push_back(
        {.node = "",
         .component = "Transform3D",
         .property = "position",
         .type = PropertyType::Vector3,
         .keys = {
             animationKey(0.0f, Vec3(0.0f, -0.3f, 0.0f)),
             animationKey(2.0f, Vec3(0.0f, -0.3f, 0.0f)),
             animationKey(5.0f, Vec3(0.0f, 2.7f, 0.0f)),
             animationKey(7.0f, Vec3(0.0f, 2.7f, 0.0f)),
             animationKey(10.0f, Vec3(0.0f, -0.3f, 0.0f)),
         }}
    );

    return lift;
}

// Лампа: яркость ступеньками, как у старой лампы с плохим контактом.
// Лампа мигает: яркость света ступеньками, а светящаяся колба гаснет, пока
// свет просел, - днём свет точечного источника не виден, колба видна.
AnimationData lampFlicker()
{
    AnimationData lamp;
    lamp.length = 3.0f;
    lamp.loop = AnimationLoop::Loop;
    AnimationTrack intensity{.node = "", .component = "", .property = "intensity", .type = PropertyType::Float};
    AnimationTrack bulb{.node = "Bulb", .component = "", .property = "active", .type = PropertyType::Bool};
    constexpr float kBright = 800.0f;
    for (const auto& [time, value] : std::vector<std::pair<float, float>>{
             {0.0f, kBright},
             {1.2f, 150.0f},
             {1.3f, kBright},
             {1.45f, 100.0f},
             {1.55f, 700.0f},
             {2.4f, 300.0f},
             {2.5f, kBright}
         }) {
        intensity.keys.push_back(animationKey(time, value, CurveTangent::Constant));
        bulb.keys.push_back(animationKey(time, value >= kBright * 0.5f, CurveTangent::Constant));
    }
    lamp.tracks.push_back(std::move(intensity));
    lamp.tracks.push_back(std::move(bulb));

    return lamp;
}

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

// Гибкость на ветру мелочи и деревьев мира (поле материала windFlexibility).
constexpr float kGrassFlexibility = 1.0f;
constexpr float kFlowersFlexibility = 0.8f;
constexpr float kTreeFlexibility = 0.06f;
// Дым костров и труб догоняет ветер мира примерно за полторы секунды.
constexpr float kSmokeWindInfluence = 0.6f;

// windInfluence 0 - без модуля ветра.
ParticleEffectData smoke(float windInfluence)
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
    if (windInfluence > 0.0f) {
        effect.modules.push_back(makeParticleModule(WindModule{.influence = windInfluence}));
    }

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

// Искры вдоль провода: рождаются по всей длине сплайна узла (фигура Spline)
// и сыплются вниз.
ParticleEffectData wireSparks()
{
    ParticleEffectData effect;
    effect.material = {builtin::kAdditiveParticleMaterial};
    EmissionModule emission;
    emission.rate = constantValue(25.0f);
    ShapeModule shape;
    shape.shape = ParticleShape::Spline;
    shape.randomDirection = 0.6f;
    StartModule start;
    start.lifetime = rangeValue(0.3f, 0.7f);
    start.speed = rangeValue(0.5f, 2.0f);
    start.size = rangeValue(0.03f, 0.06f);
    start.color.mode = ParticleColorMode::Range;
    start.color.color = {1.0f, 0.95f, 0.7f, 1.0f};
    start.color.colorMax = {1.0f, 0.6f, 0.25f, 1.0f};
    effect.modules = {
        makeParticleModule(emission),
        makeParticleModule(shape),
        makeParticleModule(start),
        makeParticleModule(GravityModule{}),
    };

    return effect;
}

// Удар: вспышка мелких светлых частиц из точки попадания, разлетаются и
// гаснут за треть секунды. Только залпом (emit), без постоянного рождения.
ParticleEffectData punchImpact()
{
    ParticleEffectData effect;
    effect.loop = false;
    effect.material = {builtin::kAdditiveParticleMaterial};
    EmissionModule emission;
    emission.rate = constantValue(0.0f);
    ShapeModule shape;
    shape.shape = ParticleShape::Sphere;
    shape.radius = 0.05f;
    StartModule start;
    start.lifetime = rangeValue(0.15f, 0.35f);
    start.speed = rangeValue(1.5f, 3.5f);
    start.size = rangeValue(0.02f, 0.06f);
    start.color.mode = ParticleColorMode::Range;
    start.color.color = {1.0f, 0.95f, 0.8f, 1.0f};
    start.color.colorMax = {1.0f, 0.7f, 0.35f, 1.0f};
    ColorOverLifetimeModule fade;
    fade.gradient.alphas = {
        {.time = 0.0f, .alpha = 1.0f},
        {.time = 1.0f, .alpha = 0.0f},
    };
    effect.modules = {
        makeParticleModule(emission),
        makeParticleModule(shape),
        makeParticleModule(start),
        makeParticleModule(GravityModule{}),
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

// Шарики краски тира: летят по дуге и разбиваются о стену, оставляя на ней
// брызги - декали удара (модуль Collision с материалом декали).
ParticleEffectData paintBalls(ResourceId splat)
{
    ParticleEffectData effect;
    EmissionModule emission;
    emission.rate = constantValue(2.0f);
    ShapeModule shape;
    shape.shape = ParticleShape::Cone;
    shape.radius = 0.05f;
    shape.angle = 6.0f;
    StartModule start;
    start.lifetime = constantValue(4.0f);
    start.speed = rangeValue(9.0f, 11.0f);
    start.size = constantValue(0.12f);
    // Цвет шарика - цвет брызг (материал PaintSplat).
    start.color.color = {0.15f, 0.35f, 1.0f, 1.0f};
    CollisionModule collision;
    collision.lifetimeLoss = 1.0f;
    collision.decal = {splat};
    collision.decalSize = 0.7f;
    collision.decalLifetime = 30.0f;
    collision.decalsPerSecond = 3.0f;
    effect.modules = {
        makeParticleModule(emission),
        makeParticleModule(shape),
        makeParticleModule(start),
        makeParticleModule(GravityModule{}),
        makeParticleModule(collision),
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
    // Цилиндр меряется радиусом и высотой, а не коробкой: size - его
    // описанная коробка.
    if (kind == BlockoutKind::Cylinder) {
        shape.setRadius(size.x * 0.5f);
        shape.setHeight(size.y);
    }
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

// HUD витрины: здоровье, монетки, подсказки, вспышка удара, заливка и затемнение.
void addHud(const Generator& generator, Node& root, Interactor& interactor)
{
    auto& canvas = root.addChild<UiCanvas>("HUD");
    auto& flash = canvas.addChild<Panel>("Flash");
    place(flash, Vec2(0.0f), Vec2(1.0f), Vec2(0.0f), Vec2(0.0f));
    flash.setColor(Vec4(0.0f));
    auto& tint = canvas.addChild<Panel>("Tint");
    place(tint, Vec2(0.0f), Vec2(1.0f), Vec2(0.0f), Vec2(0.0f));
    tint.setColor(Vec4(0.0f));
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
    // Покрывала на весь экран и точка прицела только видны: щелчки идут
    // сквозь них в игру (ходьба по щелчку, выделение юнитов).
    for (Panel* overlay : {&flash, &tint, &crosshair, &fade}) {
        overlay->setPointerFilter(PointerFilter::Ignore);
    }
    generator.script(canvas, "ShowcaseHud", {{"coinSound", ResourceRef{generator.sound("Coin").id}}});
}

// Скорости манекена-игрока, м/с: с ними шаги его анимаций не скользят.
constexpr float kDummyWalkSpeed = 1.6f;
constexpr float kDummyRunSpeed = 4.0f;
constexpr float kDummyCrouchSpeed = 0.9f;

// Риги камеры игрока: от третьего лица (с начала), от первого и сверху (в
// своих зонах).
struct PlayerRigs {
    Camera3D* camera = nullptr;
    Node3D* third = nullptr;
    Node3D* first = nullptr;
    Node3D* top = nullptr;
};

// Аниматор манекена на узле персонажа: его анимации и скорости, с какими
// сняты шаги.
CharacterAnimator& addDummyAnimator(const Generator& generator, Node& node)
{
    auto& animator = node.addComponent<CharacterAnimator>();
    const auto& clips = generator.assets.dummyAnimations;
    animator.idle = {clips.at("Idle")};
    animator.walk = {clips.at("Walk")};
    animator.run = {clips.at("Run")};
    animator.crouch = {clips.at("Crouch")};
    animator.crouchWalk = {clips.at("CrouchWalk")};
    animator.jump = {clips.at("Jump")};
    animator.walkSpeed = kDummyWalkSpeed;
    animator.runSpeed = kDummyRunSpeed;
    animator.crouchSpeed = kDummyCrouchSpeed;

    return animator;
}

// visit для узла и всех узлов его ветки.
void forEachInBranch(Node& node, const std::function<void(Node&)>& visit)
{
    visit(node);
    for (const auto& child : node.children()) {
        forEachInBranch(*child, visit);
    }
}

// Слой узла и всей его ветки.
void setLayerOfBranch(Node& node, int layer)
{
    node.setLayer(layer);
    for (const auto& child : node.children()) {
        setLayerOfBranch(*child, layer);
    }
}

// Меши ветки не отбрасывают теней.
void withoutShadows(Node& node)
{
    if (auto* renderer = node.getComponent<MeshRenderer>()) {
        renderer->castShadows = false;
    }
    for (const auto& child : node.children()) {
        withoutShadows(*child);
    }
}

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
    // Игрока замечают персонажи с восприятием: боец ринга, стражники.
    player.addComponent<Perceivable>().faction = kPlayerFaction;
    player.addComponent<InputContext>();
    generator.script(player, "Carrier", {{"camera", NodeRef{camera.id()}}});
    auto& steps = player.addComponent<FootstepSounds>();
    steps.setClips({generator.sound("FootstepGrass1"), generator.sound("FootstepGrass2")});
    steps.setSurfaces({
        {.material = {generator.assets.wood},
         .clips = {generator.sound("FootstepWood1"), generator.sound("FootstepWood2")}},
        {.material = {generator.assets.stone},
         .clips = {generator.sound("FootstepStone1"), generator.sound("FootstepStone2")}},
    });
    // Манекен с костями: аниматор выбирает его анимации по движению;
    // скорости контроллера - те, с какими сняты шаги.
    auto* body = dynamic_cast<Node3D*>(scene.instantiate(Ref<Prefab>{generator.assets.dummy}, player));
    REQUIRE(body);
    setLayerOfBranch(*body, kPlayerBodyLayer);
    auto& walker = *player.getComponent<PlayerController>();
    walker.setWalkSpeed(kDummyWalkSpeed);
    walker.setSprintSpeed(kDummyRunSpeed);
    walker.setCrouchSpeed(kDummyCrouchSpeed);
    addDummyAnimator(generator, player);
    // Ноги по земле: на ступеньках каждая стопа - на своей ступени.
    auto& feet = player.addComponent<FootIK>();
    const auto bone = [&](const char* path) {
        Node* found = body->find(path);
        REQUIRE(found);

        return NodeRef{found->id()};
    };
    feet.leftFoot = bone("Dummy/Hips/Thigh.L/Shin.L/Foot.L");
    feet.rightFoot = bone("Dummy/Hips/Thigh.R/Shin.R/Foot.R");
    feet.hips = bone("Dummy/Hips");
    // Шаги звучат, когда стопа опускается, - в такт анимации.
    steps.setFeet({feet.leftFoot, feet.rightFoot});
    // Слышно с головы игрока, а не с камеры за его спиной: камера у стены
    // снаружи дома иначе слышала бы улицу.
    Node3D& head = at(player, "Head", {0.0f, 1.65f, 0.0f});
    if (auto* ears = camera.getComponent<AudioListener>()) {
        ears->hearFrom = NodeRef{head.id()};
    }

    // Руки от первого лица рисует только их камера.
    camera.setCullingMask(kAllLayers & ~kArmsMask);
    PlayerRigs rigs;
    rigs.camera = &camera;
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

// Компонент скрипта type на узле.
Component& scriptOf(Node& node, std::string_view type)
{
    for (const auto& component : node.components()) {
        if (component->typeName() == type) {
            return *component;
        }
    }
    FAIL("the node has the script");
    throw std::logic_error("unreachable");
}

// Экземпляр префаба prefab под parent в position.
Node3D& placePrefab(Scene& scene, Node& parent, ResourceId prefab, const Vec3& position)
{
    auto* node = dynamic_cast<Node3D*>(scene.instantiate(Ref<Prefab>{prefab}, parent));
    REQUIRE(node);
    node->transform().setPosition(position);

    return *node;
}

// Портал в сцену target (экземпляр префаба портала): затемнение при входе и
// подсказка text у арки.
void addPortal(
    const Generator& generator,
    Node& parent,
    const Vec3& position,
    ResourceId target,
    const char* text,
    const char* arrival = ""
)
{
    Scene& scene = *parent.scene();
    Node3D& portal = placePrefab(scene, parent, generator.assets.portal, position);
    Node* gate = portal.find("Gate");
    Node* hintZone = portal.find("Portal Hint");
    REQUIRE(gate);
    REQUIRE(hintZone);
    REQUIRE(setProperty(scriptOf(*gate, "Portal"), "target", ResourceRef{target}, generator.registry));
    REQUIRE(setProperty(scriptOf(*gate, "Portal"), "arrival", std::string(arrival), generator.registry));
    REQUIRE(setProperty(scriptOf(*hintZone, "HintZone"), "text", std::string(text), generator.registry));
}

// Портал: арка, триггер, вихрь искр и свечение; куда ведёт и подсказку
// задаёт экземпляр.
void buildPortal(const Generator& generator, Node3D& portal)
{
    portal.addComponent<MeshRenderer>().setMaterials({{builtin::kBlockoutOrangeMaterial}});
    auto& shape = portal.addComponent<BlockoutShape>();
    shape.setKind(BlockoutKind::Arch);
    shape.setSize({3.0f, 3.5f, 0.5f});
    portal.addComponent<MeshCollider>().setSource(MeshSource::Renderer);
    Node3D& gate = at(portal, "Gate", Vec3(0.0f));
    trigger(gate, {1.6f, 2.6f, 0.8f});
    generator.script(gate, "Portal");
    auto* swirl = static_cast<Node3D*>(
        addEmitter(portal, "Swirl", generator.assets.portalSparks, {0.0f, 1.4f, 0.0f}).owner()
    );
    swirl->transform().setRotation(Quat(glm::radians(Vec3(90.0f, 0.0f, 0.0f))));
    auto& glow = at<PointLight3D>(portal, "Glow", {0.0f, 1.5f, 0.5f});
    glow.setColor({0.5f, 0.4f, 1.0f});
    glow.setIntensity(300.0f);
    glow.setRange(6.0f);
    hint(generator, portal, "Portal Hint", {0.0f, 0.0f, 3.0f}, {6.0f, 3.0f, 3.0f}, "");
}

// Звучащий узел: источник клипа sound на узле name в position. Спад - до
// полной тишины на maxDistance: при спаде "как в жизни" каждый стенд тихо
// слышен на всей поляне, и все вместе сливаются в кашу.
AudioSource& soundAt(
    const Generator& generator,
    Node& parent,
    const std::string& name,
    const Vec3& position,
    std::string_view sound,
    float maxDistance
)
{
    auto& source = at(parent, name, position).addComponent<AudioSource>();
    source.setClip(generator.sound(sound));
    source.setLoop(true);
    SpatialSound spatial = source.spatialSound();
    spatial.maxDistance = maxDistance;
    spatial.rolloff = AudioRolloff::Linear;
    source.setSpatialSound(spatial);

    return source;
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
    light.setIntensity(2500.0f);
    light.setRange(12.0f);
    light.setShadows(ShadowMode::Soft);
    generator.script(light, "Flicker");
    soundAt(generator, campfire, "Crackle", {0.0f, 0.3f, 0.0f}, "Fire", 9.0f).setVolume(0.6f);
}

// Монетка: крутится, качается, подбирается.
void buildCoin(const Generator& generator, Node3D& coin)
{
    coin.addComponent<Rotator>().setSpeed(120.0f);
    coin.addComponent<Oscillator>().setPositionAmplitude({0.0f, 0.15f, 0.0f});
    coin.addComponent<SphereCollider>().setTrigger(true);
    coin.addComponent<Pickup>().setItem("coin");
    // Ребром к игроку: поворот - у модели, качание и вращение - у монетки,
    // поэтому монетка качается вверх-вниз, а не вдоль своей наклонённой оси.
    Node3D& model = meshNode(coin, "Model", builtin::kCylinderMesh, generator.assets.coinMaterial, Vec3(0.0f));
    model.transform().setScale({0.5f, 0.06f, 0.5f});
    model.transform().setRotation(Quat(glm::radians(Vec3(90.0f, 0.0f, 0.0f))));
}

// Ряд монеток: экземпляры префаба, качаются вразнобой.
void addCoins(const Generator& generator, Node& parent, const Vec3& from, const Vec3& step, int count)
{
    for (int i = 0; i < count; ++i) {
        Node3D& coin = placePrefab(
            *parent.scene(),
            parent,
            generator.assets.coin,
            from + step * static_cast<float>(i) + Vec3(0.0f, 1.0f, 0.0f)
        );
        coin.setName("Coin " + std::to_string(i + 1));
        coin.getComponent<Oscillator>()->setPhase(static_cast<float>(i) / static_cast<float>(count));
    }
}

Node3D& cameraZone(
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
    generator.script(
        zone,
        "CameraZone",
        {{"rig", NodeRef{rig.id()}},
         {"fallback", NodeRef{rigs.third->id()}},
         {"camera", NodeRef{rigs.camera->id()}},
         {"bodyLayers", static_cast<int>(kPlayerBodyMask)}}
    );

    return zone;
}

// Небо сцены root: материал шейдера Physical со своими облаками
// (assets.skies по имени сцены).
void setSky(const Generator& generator, Node& root)
{
    auto* environment = dynamic_cast<Environment*>(root.find("Environment"));
    REQUIRE(environment);
    const auto sky = generator.assets.skies.find(root.name());
    REQUIRE(sky != generator.assets.skies.end());
    environment->sky = ResourceRef{sky->second};
}

// Всё, что даёт постобработка, в каждой сцене: облака своего неба, лучи
// солнца между предметами, блики объектива от солнца (порог выше огня и
// ламп: от них блики висели бы по всему кадру). Затенение окружением, объёмная дымка, TAA, свечение и размытие
// в движении включены по умолчанию; отражённый свет добавляет
// addBouncedLight. Настройки камеры - чтобы сцена добавила своё.
// Яркость после экспозиции, выше которой источник даёт блики: диск солнца
// во много раз ярче, огонь и лампы - нет.
constexpr float kSunFlareThreshold = 50.0f;

PostProcessSettings& sceneLook(const Generator& generator, Scene& scene)
{
    setSky(generator, *scene.root());
    PostProcessSettings& frameLook = cameraOf(scene).postProcess();
    frameLook.set(&PostProcessEffects::lightShafts, &LightShafts::enabled, true);
    frameLook.set(&PostProcessEffects::lightShafts, &LightShafts::intensity, 0.5f);
    frameLook.set(&PostProcessEffects::lensFlare, &LensFlare::enabled, true);
    frameLook.set(&PostProcessEffects::lensFlare, &LensFlare::intensity, 0.3f);
    frameLook.set(&PostProcessEffects::lensFlare, &LensFlare::threshold, kSunFlareThreshold);
    // Глаз привыкает к тёмной комнате втрое быстрее, чем по умолчанию: в
    // дом заходят на секунды, а не на минуту.
    frameLook.set(&PostProcessEffects::autoExposure, &AutoExposure::speedDown, 3.0f);

    return frameLook;
}

// Отражённый свет над всей площадкой ветки (сцены или квартала мира): сетка
// GI её последним узлом; в мире у каждого квартала своя, а не одна на все
// кварталы с полями между ними.
// Кадр берёт первый по порядку объём GI, где стоит камера, поэтому объёмы
// домов (indoorLook), вошедшие в сцену раньше, внутри берут верх.
// Коробка - по всем мешам сцены с запасом; высота - от земли до крыш.
constexpr float kSceneGiMargin = 4.0f;
constexpr float kSceneGiHeight = 12.0f;
constexpr float kSceneGiSpacing = 3.5f;

void meshExtent(const Node& node, Vec3& low, Vec3& high)
{
    if (const auto* spatial = dynamic_cast<const Node3D*>(&node); spatial && node.getComponent<MeshRenderer>()) {
        low = glm::min(low, spatial->worldPosition());
        high = glm::max(high, spatial->worldPosition());
    }
    for (const auto& child : node.children()) {
        meshExtent(*child, low, high);
    }
}

void addBouncedLight(Node& branch)
{
    branch.scene()->updateTransforms();
    Vec3 low(std::numeric_limits<float>::max());
    Vec3 high(std::numeric_limits<float>::lowest());
    meshExtent(branch, low, high);
    if (low.x > high.x) {
        return;
    }
    const auto* spatial = dynamic_cast<const Node3D*>(&branch);
    const Vec3 center = (low + high) * 0.5f - (spatial ? spatial->worldPosition() : Vec3(0.0f));
    auto& light = at(branch, "Bounced Light", {center.x, kSceneGiHeight * 0.5f - 1.0f, center.z})
                      .addComponent<GiVolume>();
    light.size = {high.x - low.x + 2.0f * kSceneGiMargin, kSceneGiHeight, high.z - low.z + 2.0f * kSceneGiMargin};
    light.spacing = kSceneGiSpacing;
}

// Мягкие тени у всех источников света ветки node (солнце, лампы, факелы).
void softShadows(Node& node)
{
    if (auto* light = dynamic_cast<Light3D*>(&node)) {
        light->setShadows(ShadowMode::Soft);
    }
    for (const auto& child : node.children()) {
        softShadows(*child);
    }
}

// Отступ проб GI комнаты от стен, метры: пробы стоят внутри, а не за
// стеной, и сетка на полшага за ними покрывает стены и потолок.
constexpr float kRoomProbeInset = 0.45f;
constexpr float kRoomGiSpacing = 1.0f;
// Пробы комнаты (будка - 7 x 4 x 7) переснимаются за пятую долю секунды:
// свет не собирается кусками, а кадр не тратит на них больше, чем на сцену.
constexpr int kRoomProbesPerFrame = 16;

// Сетка GI комнаты размера size (внутри стен) с серединой в узле node.
GiVolume& roomGi(Node3D& node, const Vec3& size, float spacing = kRoomGiSpacing)
{
    auto& light = node.addComponent<GiVolume>();
    light.size = glm::max(size - Vec3(2.0f * kRoomProbeInset), Vec3(spacing));
    light.spacing = spacing;
    light.probesPerFrame = kRoomProbesPerFrame;

    return light;
}

// Дом размера size с полом в узле house: внутри темнее (глаз не привыкает до
// конца) и свет из двери отражается от стен и пола сеткой GI.
void indoorLook(Node3D& house, const Vec3& size)
{
    Node3D& inside = at(house, "Indoor Look", {0.0f, size.y * 0.5f, 0.0f});
    auto& volume = inside.addComponent<PostProcessVolume>();
    volume.shape = {.type = ZoneShapeType::Box, .size = size, .blendDistance = 1.0f};
    volume.settings.set(&PostProcessEffects::autoExposure, &AutoExposure::compensation, -0.7f);
    roomGi(inside, size);
}

// Руки от первого лица: вторая камера у главной рисует только их слой поверх
// мира и стирает лишь глубину, поэтому руки не уходят в стены. Камера
// выключена, пока её не включит ринг.
Camera3D& addArms(const Generator& generator, Scene& scene, const PlayerRigs& rigs)
{
    auto& arms = rigs.camera->addChild<Camera3D>("Arms Camera");
    arms.setOrder(rigs.camera->order() + 1);
    arms.setClear(CameraClear::DepthOnly);
    arms.setCullingMask(kArmsMask);
    arms.setClipPlanes(0.01f, 10.0f);
    arms.setActive(false);
    auto* model = dynamic_cast<Node3D*>(scene.instantiate(Ref<Prefab>{generator.assets.arms}, arms));
    REQUIRE(model);
    setLayerOfBranch(*model, kArmsLayer);
    // Тень рук упала бы на мир, которого они не касаются.
    withoutShadows(*model);
    auto* player = model->getComponent<AnimationPlayer>();
    REQUIRE(player);
    player->autoplay = {generator.assets.armsAnimations.at("Guard")};

    return arms;
}

// Точка мира для точки local квартала area (узел квартала - ребёнок корня
// без поворота): деревьям поведения нужны точки мира.
Vec3 worldOf(const Node3D& area, const Vec3& local)
{
    return area.transform().position() + local;
}

// Пол квартала: площадка size с верхом на его высоте.
void areaFloor(Node3D& area, const Vec3& size)
{
    block(
        area,
        "Floor",
        BlockoutKind::Box,
        {size.x, 1.0f, size.z},
        {0.0f, -1.0f, 0.0f},
        builtin::kBlockoutFloorMaterial
    );
}

// Вид квартала: объём постобработки над его площадкой size, плавно
// смешанный с видом мира на краю. Настройки - чтобы квартал добавил своё.
constexpr float kAreaLookHeight = 12.0f;
constexpr float kAreaLookBlend = 6.0f;

PostProcessSettings& areaLook(Node3D& area, const Vec3& size)
{
    Node3D& look = at(area, "Area Look", {0.0f, kAreaLookHeight * 0.5f, 0.0f});
    auto& volume = look.addComponent<PostProcessVolume>();
    volume.shape =
        {.type = ZoneShapeType::Box, .size = {size.x, kAreaLookHeight, size.z}, .blendDistance = kAreaLookBlend};

    return volume.settings;
}

// Табличка квартала area на дороге из деревни: столб с доской у края его
// площадки size и подсказка text, пока игрок рядом.
constexpr float kSignBeyondFloor = 3.0f;
constexpr float kSignZone = 5.0f;

void areaSign(const Generator& generator, Node& root, const Node3D& area, const Vec3& size, const char* text)
{
    const Vec3 centre = area.transform().position();
    const Vec3 towardVillage = glm::normalize(kVillageAt - centre);
    // Луч из середины к деревне выходит из площадки на ближней стороне.
    const float toEdge = std::min(
        towardVillage.x != 0.0f ? size.x * 0.5f / std::abs(towardVillage.x) : std::numeric_limits<float>::max(),
        towardVillage.z != 0.0f ? size.z * 0.5f / std::abs(towardVillage.z) : std::numeric_limits<float>::max()
    );
    Node3D& sign = at(root, std::string(area.name()) + " Sign", centre + towardVillage * (toEdge + kSignBeyondFloor));
    // Доска поперёк дороги из деревни.
    sign.transform().setRotation(glm::quatLookAt(towardVillage, math::kWorldUp));
    block(sign, "Post", BlockoutKind::Box, {0.15f, 1.6f, 0.15f}, Vec3(0.0f), builtin::kBlockoutDarkMaterial);
    block(sign, "Board", BlockoutKind::Box, {1.4f, 0.6f, 0.08f}, {0.0f, 1.3f, 0.0f}, builtin::kBlockoutOrangeMaterial);
    hint(generator, sign, "Sign Hint", Vec3(0.0f), Vec3(kSignZone, 3.0f, kSignZone), text);
}

// Зона, где у игрока включён скрипт script (автомат тира, удары двора).
void abilityZone(
    const Generator& generator,
    Node3D& area,
    const std::string& name,
    const Vec3& size,
    const char* script
)
{
    Node3D& zone = at(area, name, {0.0f, 0.0f, 0.0f});
    trigger(zone, size);
    REQUIRE(setProperty(
        generator.script(zone, "AbilityZone"),
        "scripts",
        PropertyValue{ListValue{.items = {std::string(script)}}},
        generator.registry
    ));
}

// Деревня - середина мира: монетки, костёр, лава, ящики, хижина, двор с
// видом сверху, платформа и порталы в отдельные сцены.
void buildVillage(const Generator& generator, Scene& scene, Node3D& area, const PlayerRigs& rigs)
{
    const Assets& assets = generator.assets;
    Node& root = area;
    areaFloor(area, kVillageArea);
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
    indoorLook(hut, {7.0f, 3.0f, 7.0f});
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

    addPortal(generator, root, {0.0f, 0.0f, -20.0f}, assets.sunset, "showcase.hint.portal");
    Node3D& gladeDoor = at(root, "Glade Door", {20.0f, 0.0f, 12.0f});
    gladeDoor.transform().setRotation(Quat(glm::radians(Vec3(0.0f, -90.0f, 0.0f))));
    addPortal(generator, gladeDoor, Vec3(0.0f), assets.glade, "showcase.hint.gladePortal");
}

// Мастерская: верёвка на скреплениях, калитка на петле, ящик на пружине,
// ледяной скат и прыгучие мячи.
// Боксёрский ринг: помост, столбы, канаты с трёх сторон (с востока вход),
// тяжёлая груша на шарнире под стрелой. На ринге - вид от первого лица и
// руки второй камерой, удары двигают грушу.
// Карта навигации области - как её запекла бы кнопка редактора, в файл file
// рядом со сценой, и в map области.
void bakeInto(const Generator& generator, Scene& scene, NavigationRegion3D& region, const char* file)
{
    std::string error;
    // Квартал мира сдвинут: карта печётся по точкам мира.
    scene.updateTransforms();
    const auto map = bakeNavigation(scene, region, error);
    INFO(error);
    REQUIRE(map);
    REQUIRE(writeNavigationMeshFile(kShowcase / file, *map));
    region.map = {generator.add(file)};
}

// Высота помоста ринга и половина его стороны, м.
constexpr float kRingFloor = 0.2f;
constexpr float kRingHalf = 2.4f;

// Помост с угловыми стойками и канатами с трёх сторон; сторона +X открыта -
// вход. Помост встаёт под floorParent (у ринга с бойцом - под областью
// навигации, чтобы карта была только на помосте).
void ringPlatform(Node3D& ring, Node& floorParent)
{
    constexpr float kHalf = kRingHalf;
    constexpr float kFloor = kRingFloor;
    block(floorParent, "Platform", BlockoutKind::Box, {5.0f, kFloor, 5.0f}, Vec3(0.0f), builtin::kBlockoutGreyMaterial);
    int post = 0;
    for (const float x : {-kHalf, kHalf}) {
        for (const float z : {-kHalf, kHalf}) {
            block(
                ring,
                "Post " + std::to_string(++post),
                BlockoutKind::Box,
                {0.15f, 1.5f, 0.15f},
                {x, kFloor, z},
                builtin::kBlockoutDarkMaterial
            );
        }
    }
    int rope = 0;
    for (const float height : {0.55f, 0.9f, 1.25f}) {
        const float y = kFloor + height;
        const auto line = [&](const Vec3& size, const Vec3& at) {
            block(
                ring,
                "Rope " + std::to_string(++rope),
                BlockoutKind::Box,
                size,
                at,
                builtin::kBlockoutOrangeMaterial
            );
        };
        line({2.0f * kHalf, 0.04f, 0.04f}, {0.0f, y, -kHalf});
        line({2.0f * kHalf, 0.04f, 0.04f}, {0.0f, y, kHalf});
        line({0.04f, 0.04f, 2.0f * kHalf}, {-kHalf, y, 0.0f});
    }
}

void addBoxingRing(
    const Generator& generator,
    const PlayerRigs& rigs,
    Camera3D& arms,
    NodeRef sparks,
    Node3D& area,
    const Vec3& position
)
{
    const Assets& assets = generator.assets;
    constexpr float kHalf = kRingHalf;
    Node3D& ring = at(area, "Boxing Ring", position);
    ringPlatform(ring, ring);

    // Стрела за задними канатами, груша висит на крюке под её концом: на
    // высоте груди и головы стоящего на помосте.
    constexpr float kBagHeight = 1.0f;
    constexpr float kBagRadius = 0.22f;
    constexpr float kHook = 2.65f;
    constexpr float kBagCenter = 1.6f;
    constexpr float kArmThickness = 0.15f;
    block(
        ring,
        "Bag Stand",
        BlockoutKind::Box,
        {0.2f, kHook + kArmThickness + 0.05f, 0.2f},
        {0.0f, 0.0f, -2.9f},
        builtin::kBlockoutDarkMaterial
    );
    block(
        ring,
        "Bag Arm",
        BlockoutKind::Box,
        {kArmThickness, kArmThickness, 2.0f},
        {0.0f, kHook, -1.95f},
        builtin::kBlockoutDarkMaterial
    );
    Node3D& bag = at(ring, "Heavy Bag", {0.0f, kBagCenter, -1.0f});
    auto& body = bag.addComponent<RigidBody>();
    body.setMass(30.0f);
    body.setLinearDamping(0.3f);
    body.setAngularDamping(0.8f);
    auto& shape = bag.addComponent<CylinderCollider>();
    shape.setRadius(kBagRadius);
    shape.setHeight(kBagHeight);
    // Одна точка на крюке, поворот свободный: груша качается и крутится.
    bag.addComponent<PointJoint>().setAnchor({0.0f, kHook - kBagCenter, 0.0f});
    Node3D& leather = meshNode(bag, "Model", builtin::kCylinderMesh, assets.leatherMaterial, Vec3(0.0f));
    leather.transform().setScale({2.0f * kBagRadius, kBagHeight, 2.0f * kBagRadius});
    const float strap = kHook - kBagCenter - kBagHeight * 0.5f;
    Node3D& chain = meshNode(
        bag,
        "Strap",
        builtin::kCubeMesh,
        assets.crateMaterial,
        {0.0f, kBagHeight * 0.5f + strap * 0.5f, 0.0f}
    );
    chain.transform().setScale({0.03f, strap, 0.03f});
    auto& thud = bag.addComponent<AudioSource>();
    thud.setClip(generator.sound("BoxImpact2"));
    thud.setPlayOnStart(false);
    thud.setLoop(false);

    Node3D& zone = cameraZone(generator, ring, "Ring Zone", {2.0f * kHalf, 3.0f, 2.0f * kHalf}, rigs, *rigs.first);
    const auto& clips = assets.armsAnimations;
    generator.script(
        zone,
        "Boxer",
        {{"armsCamera", NodeRef{arms.id()}},
         {"guard", ResourceRef{clips.at("Guard")}},
         {"jab", ResourceRef{clips.at("Jab")}},
         {"cross", ResourceRef{clips.at("Cross")}},
         {"impactSparks", sparks}}
    );
    hint(generator, ring, "Boxing Hint", Vec3(0.0f), {6.0f, 3.0f, 6.0f}, "showcase.hint.boxing");
}

// Дерево бойца: пока игрок на ринге - подойти, повернуться и ударить (не
// чаще раза в секунду), иначе вернуться в середину ринга и ждать.
ResourceId writeFighterTree(const Generator& generator, const Vec3& centre)
{
    const TypeRegistry& registry = generator.registry;
    behavior::Condition inRing;
    inRing.key = "inRing";
    behavior::MoveTo approach;
    approach.target = "target";
    approach.repathDistance = 0.3f;
    behavior::LookAt face;
    face.target = "target";
    face.turnSpeed = 540.0f;
    behavior::Cooldown rest;
    rest.seconds = 0.9f;
    behavior::CallMethod punch;
    punch.component = "MeleeFighter";
    punch.method = "punchTarget";
    behavior::MoveTo home;
    home.target = "centre";
    behavior::Wait wait;
    wait.seconds = 0.5f;
    BehaviorTreeData tree;
    tree.keys = {{"target", NodeRef{}}, {"inRing", false}, {"centre", centre}};
    tree.root = behaviorNodeData(
        registry,
        behavior::Selector{},
        {behaviorNodeData(
             registry,
             inRing,
             {behaviorNodeData(
                 registry,
                 behavior::Sequence{},
                 {behaviorNodeData(registry, approach),
                  behaviorNodeData(registry, face),
                  behaviorNodeData(registry, rest, {behaviorNodeData(registry, punch)})}
             )}
         ),
         behaviorNodeData(
             registry,
             behavior::Sequence{},
             {behaviorNodeData(registry, home), behaviorNodeData(registry, wait)}
         )}
    );
    std::string error;
    REQUIRE_MESSAGE(buildBehaviorTree(registry, tree, error), error);
    fs::create_directories((kShowcase / kFighterTree).parent_path());
    REQUIRE(writeBehaviorTreeFile(kShowcase / kFighterTree, tree));

    return generator.add(kFighterTree);
}

// Второй ринг: манекен с деревом поведения держится помоста (карта навигации
// только на нём), подходит к игроку и бьёт в ответ; у обоих здоровье. Бой от
// первого лица в тех же руках, что на первом ринге.
void addFighterRing(
    const Generator& generator,
    const PlayerRigs& rigs,
    Camera3D& arms,
    NodeRef sparks,
    Node3D& area,
    const Vec3& position
)
{
    const Assets& assets = generator.assets;
    Scene& scene = *area.scene();
    constexpr float kHalf = kRingHalf;
    Node3D& ring = at(area, "Fighter Ring", position);
    auto& region = at<NavigationRegion3D>(ring, "Ring Navigation", Vec3(0.0f));
    ringPlatform(ring, region);
    Node3D& centre = at(ring, "Ring Centre", {0.0f, kRingFloor, 0.0f});

    Node3D& fighter = placePrefab(scene, ring, assets.dummy, {0.0f, kRingFloor, -1.0f});
    fighter.setName("Fighter");
    fighter.addComponent<CharacterController>();
    auto& walker = fighter.addComponent<NavigationAgent>();
    walker.speed = kDummyWalkSpeed;
    walker.stoppingDistance = 1.0f;
    auto& animator = addDummyAnimator(generator, fighter);
    animator.idle = {assets.dummyAnimations.at("Guard")};
    const auto bone = [&](const char* path) {
        Node* found = fighter.find(path);
        REQUIRE(found);

        return NodeRef{found->id()};
    };
    auto* player = fighter.getComponent<AnimationPlayer>();
    REQUIRE(player);
    player->layers = {{.name = "Punch", .mask = {bone("Dummy/Hips/Spine")}}};
    auto& ragdoll = fighter.addComponent<Ragdoll>();
    ragdoll.setParts(ragdollParts(fighter, scene.services().resources(), kDefaultRagdollMass));
    REQUIRE_FALSE(ragdoll.parts().empty());
    ragdoll.setMode(RagdollMode::Animated);
    auto& health = fighter.addComponent<Health>();
    health.setInvulnerableTime(0.2f);
    auto& respawn = fighter.addComponent<Respawner>();
    respawn.setSpawnPoint({centre.id()});
    respawn.setDelay(4.0f);
    auto& eyes = fighter.addComponent<Perception>();
    eyes.faction = kFighterFaction;
    eyes.sightRange = 8.0f;
    eyes.sightAngle = 220.0f;
    eyes.noticeSeconds = 0.1f;
    eyes.targetKey = "target";
    auto& thud = fighter.addComponent<AudioSource>();
    thud.setClip(generator.sound("BoxImpact1"));
    thud.setPlayOnStart(false);
    thud.setLoop(false);
    auto& agent = fighter.addComponent<BehaviorAgent>();
    agent.tree = {writeFighterTree(generator, worldOf(area, position + Vec3(0.0f, kRingFloor, 0.0f)))};
    generator.script(
        fighter,
        "MeleeFighter",
        {{"ring", NodeRef{centre.id()}},
         {"ringHalfSize", kHalf - 0.1f},
         {"punch", ResourceRef{assets.dummyAnimations.at("Punch")}},
         {"hit", ResourceRef{assets.dummyAnimations.at("Hit")}},
         {"chest", bone("Dummy/Hips/Spine/Chest")},
         {"impactSparks", sparks}}
    );

    Node3D& zone = cameraZone(generator, ring, "Ring Zone", {2.0f * kHalf, 3.0f, 2.0f * kHalf}, rigs, *rigs.first);
    const auto& clips = assets.armsAnimations;
    generator.script(
        zone,
        "Boxer",
        {{"armsCamera", NodeRef{arms.id()}},
         {"guard", ResourceRef{clips.at("Guard")}},
         {"jab", ResourceRef{clips.at("Jab")}},
         {"cross", ResourceRef{clips.at("Cross")}},
         {"impactSparks", sparks}}
    );
    hint(generator, ring, "Fighter Hint", Vec3(0.0f), {6.0f, 3.0f, 6.0f}, "showcase.hint.fighter");
    bakeInto(generator, scene, region, kFighterRingMap);
}

// Дерево стражника: заметил - бежит и бьёт; потерял - обыскивает место, где
// видел последний раз; услышал - поворачивается и идёт на шум; иначе обходит
// два поста. Выбор каждый тик начинает с первой ветки: увиденный игрок
// перебивает поиск, поиск - шум, шум - обход.
ResourceId writeGuardTree(const Generator& generator)
{
    const TypeRegistry& registry = generator.registry;
    const auto node = [&](const BehaviorNode& prototype, std::vector<BehaviorNodeData> children = {}) {
        return behaviorNodeData(registry, prototype, std::move(children));
    };
    const auto condition = [&](const char* key, BehaviorNodeData branch) {
        behavior::Condition result;
        result.key = key;

        return node(result, {std::move(branch)});
    };
    const auto moveTo = [&](const char* key) {
        behavior::MoveTo result;
        result.target = key;
        result.repathDistance = 0.3f;

        return node(result);
    };
    const auto wait = [&](float seconds) {
        behavior::Wait result;
        result.seconds = seconds;
        result.randomSeconds = 1.0f;

        return node(result);
    };
    const auto clear = [&](const char* key) {
        behavior::SetValue result;
        result.key = key;
        result.value = "0 0 0";

        return node(result);
    };
    behavior::LookAt face;
    face.target = "target";
    face.turnSpeed = 540.0f;
    behavior::LookAt listen;
    listen.target = "heard";
    behavior::Cooldown rest;
    rest.seconds = 0.8f;
    behavior::CallMethod punch;
    punch.component = "MeleeFighter";
    punch.method = "punchTarget";
    BehaviorTreeData tree;
    tree.keys = {
        {"target", NodeRef{}},
        {"lastSeen", Vec3(0.0f)},
        {"heard", Vec3(0.0f)},
        {"postA", Vec3(0.0f)},
        {"postB", Vec3(0.0f)},
    };
    tree.root = node(
        behavior::Selector{},
        {condition("target", node(behavior::Sequence{}, {moveTo("target"), node(face), node(rest, {node(punch)})})),
         condition("lastSeen", node(behavior::Sequence{}, {moveTo("lastSeen"), wait(2.0f), clear("lastSeen")})),
         condition("heard", node(behavior::Sequence{}, {node(listen), moveTo("heard"), wait(1.0f), clear("heard")})),
         node(behavior::Sequence{}, {moveTo("postA"), wait(1.5f), moveTo("postB"), wait(1.5f)})}
    );
    std::string error;
    REQUIRE_MESSAGE(buildBehaviorTree(registry, tree, error), error);
    fs::create_directories((kShowcase / kGuardTree).parent_path());
    REQUIRE(writeBehaviorTreeFile(kShowcase / kGuardTree, tree));

    return generator.add(kGuardTree);
}

// Дерево манекена загона: видит морковку в руках игрока - идёт за ней;
// потерял из виду (её загородил игрок, стенка) - идёт туда, где видел
// последний раз; иначе бродит между тремя точками загона в случайном порядке.
ResourceId writeFollowerTree(const Generator& generator, const std::array<Vec3, 3>& spots)
{
    const TypeRegistry& registry = generator.registry;
    const auto node = [&](const BehaviorNode& prototype, std::vector<BehaviorNodeData> children = {}) {
        return behaviorNodeData(registry, prototype, std::move(children));
    };
    behavior::Condition sees;
    sees.key = "carrot";
    behavior::MoveTo follow;
    follow.target = "carrot";
    follow.repathDistance = 0.5f;
    behavior::Condition remembers;
    remembers.key = "lastCarrot";
    behavior::MoveTo search;
    search.target = "lastCarrot";
    behavior::SetValue forget;
    forget.key = "lastCarrot";
    forget.value = "0 0 0";
    std::vector<BehaviorNodeData> wander;
    BehaviorTreeData tree;
    tree.keys = {{"carrot", NodeRef{}}, {"lastCarrot", Vec3(0.0f)}};
    for (std::size_t i = 0; i < spots.size(); ++i) {
        const std::string key = "spot" + std::to_string(i + 1);
        tree.keys.push_back({key, spots[i]});
        behavior::MoveTo go;
        go.target = key;
        behavior::Wait idle;
        idle.seconds = 1.0f;
        idle.randomSeconds = 2.5f;
        wander.push_back(node(behavior::Sequence{}, {node(go), node(idle)}));
    }
    tree.root = node(
        behavior::Selector{},
        {node(sees, {node(follow)}),
         node(remembers, {node(behavior::Sequence{}, {node(search), node(forget)})}),
         node(behavior::RandomSelector{}, std::move(wander))}
    );
    std::string error;
    REQUIRE_MESSAGE(buildBehaviorTree(registry, tree, error), error);
    REQUIRE(writeBehaviorTreeFile(kShowcase / kFollowerTree, tree));

    return generator.add(kFollowerTree);
}

// Манекен с телом для драки: рэгдолл (попадания в части), здоровье,
// возрождение в spawn, слой удара верхней половины тела.
Node3D& addBrawlerDummy(
    const Generator& generator,
    Scene& scene,
    Node& parent,
    const std::string& name,
    const Vec3& position,
    const Node3D& spawn
)
{
    Node3D& dummy = placePrefab(scene, parent, generator.assets.dummy, position);
    dummy.setName(name);
    dummy.addComponent<CharacterController>();
    addDummyAnimator(generator, dummy);
    Node* spine = dummy.find("Dummy/Hips/Spine");
    REQUIRE(spine);
    auto* player = dummy.getComponent<AnimationPlayer>();
    REQUIRE(player);
    player->layers = {{.name = "Punch", .mask = {NodeRef{spine->id()}}}};
    auto& ragdoll = dummy.addComponent<Ragdoll>();
    ragdoll.setParts(ragdollParts(dummy, scene.services().resources(), kDefaultRagdollMass));
    REQUIRE_FALSE(ragdoll.parts().empty());
    ragdoll.setMode(RagdollMode::Animated);
    dummy.addComponent<Health>().setInvulnerableTime(0.2f);
    auto& respawn = dummy.addComponent<Respawner>();
    respawn.setSpawnPoint({spawn.id()});
    respawn.setDelay(5.0f);
    auto& thud = dummy.addComponent<AudioSource>();
    thud.setClip(generator.sound("BoxImpact1"));
    thud.setPlayOnStart(false);
    thud.setLoop(false);

    return dummy;
}

// Двор ИИ, от третьего лица. Север - стелс: три стражника обходят посты
// между укрытиями, впереди сокровище; игрок крадётся (присевшего за низким
// ящиком не видно, бег слышно дальше), бросает камни, чтобы отвлечь, и
// дерётся. Юго-восток - загон: манекены бродят и идут за морковкой, которую
// игрок держит в руках, по лестнице на уступ, в обход болота и ящика.
void buildAiYard(const Generator& generator, Scene& scene, Node3D& area)
{
    const Assets& assets = generator.assets;
    Node& root = area;
    // Стелс: прохладнее, края кадра темнее.
    PostProcessSettings& frameLook = areaLook(area, kSmallArea);
    frameLook.set(&PostProcessEffects::colorGrading, &ColorGrading::enabled, true);
    frameLook.set(&PostProcessEffects::colorGrading, &ColorGrading::temperature, -8.0f);
    frameLook.set(&PostProcessEffects::vignette, &Vignette::enabled, true);
    frameLook.set(&PostProcessEffects::vignette, &Vignette::intensity, 0.25f);
    auto& region = at<NavigationRegion3D>(root, "Yard Navigation", Vec3(0.0f));
    block(
        region,
        "Floor",
        BlockoutKind::Box,
        {40.0f, 1.0f, 40.0f},
        {0.0f, -1.0f, 0.0f},
        builtin::kBlockoutFloorMaterial
    );
    constexpr float kWall = 3.0f;
    for (const auto& [name, offset, size] : std::vector<std::tuple<const char*, Vec3, Vec3>>{
             {"Wall North", {0.0f, 0.0f, -20.0f}, {40.0f, kWall, 0.4f}},
             {"Wall South", {0.0f, 0.0f, 20.0f}, {40.0f, kWall, 0.4f}},
             {"Wall West", {-20.0f, 0.0f, 0.0f}, {0.4f, kWall, 40.0f}},
             {"Wall East", {20.0f, 0.0f, 0.0f}, {0.4f, kWall, 40.0f}},
         }) {
        block(region, name, BlockoutKind::Box, size, offset, builtin::kBlockoutDarkMaterial);
    }
    generator.script(at(root, "Gizmos", Vec3(0.0f)), "NavigationGizmos", {{"perception", true}});

    // Игрок: крадётся, шумит шагами, бьёт от третьего лица - только во дворе:
    // в остальном мире та же кнопка бросает и стреляет.
    Node3D& player = *static_cast<Node3D*>(scene.root()->find("Player"));
    auto* body = player.findComponentInChildren<AnimationPlayer>();
    REQUIRE(body);
    Node* bodySpine = body->owner()->find("Dummy/Hips/Spine");
    REQUIRE(bodySpine);
    body->layers = {{.name = "Punch", .mask = {NodeRef{bodySpine->id()}}}};
    auto& sparks = addEmitter(root, "Punch Sparks", assets.punchImpact, Vec3(0.0f, -5.0f, 0.0f));
    sparks.setPlayOnStart(false);
    const NodeRef sparksNode{sparks.owner()->id()};
    generator.script(player, "Sneak");
    generator
        .script(
            player,
            "PlayerPunch",
            {{"punch", ResourceRef{assets.dummyAnimations.at("Punch")}}, {"sparks", sparksNode}}
        )
        .setEnabled(false);
    abilityZone(generator, area, "Punch Zone", {kSmallArea.x, 4.0f, kSmallArea.z}, "PlayerPunch");
    hint(generator, root, "Stealth Hint", {0.0f, 0.0f, 13.0f}, {8.0f, 3.0f, 5.0f}, "showcase.hint.stealth");

    // Укрытия: низкие ящики (за ними прячет присед) и высокие стенки.
    int cover = 0;
    for (const auto& [offset, size] : std::vector<std::pair<Vec3, Vec3>>{
             {{-6.0f, 0.0f, 6.0f}, {2.0f, 1.0f, 1.0f}},
             {{3.0f, 0.0f, 5.0f}, {1.0f, 1.0f, 2.0f}},
             {{-2.0f, 0.0f, 1.0f}, {2.5f, 1.0f, 1.0f}},
             {{7.0f, 0.0f, -6.0f}, {2.0f, 1.0f, 1.0f}},
             {{-8.0f, 0.0f, -7.0f}, {1.0f, 1.0f, 2.5f}},
             {{-1.0f, 0.0f, -9.0f}, {2.0f, 1.0f, 1.0f}},
             {{4.0f, 0.0f, 1.0f}, {0.4f, 2.5f, 4.0f}},
             {{-11.0f, 0.0f, 0.0f}, {4.0f, 2.5f, 0.4f}},
             {{2.0f, 0.0f, -13.0f}, {4.0f, 2.5f, 0.4f}},
         }) {
        block(
            region,
            "Cover " + std::to_string(++cover),
            BlockoutKind::Box,
            size,
            offset,
            builtin::kBlockoutGreyMaterial
        );
    }
    // Сокровище у северной стены: монеты и подсказка.
    block(
        region,
        "Treasure Chest",
        BlockoutKind::Box,
        {1.6f, 0.8f, 0.9f},
        {0.0f, 0.0f, -18.5f},
        builtin::kBlockoutRedMaterial
    );
    addCoins(generator, root, {-2.0f, 0.0f, -16.5f}, {1.0f, 0.0f, 0.0f}, 5);
    hint(generator, root, "Vault Hint", {0.0f, 0.0f, -17.0f}, {6.0f, 3.0f, 4.0f}, "showcase.hint.vault");

    // Камни: поднять, бросить - стражник идёт на стук.
    for (int i = 0; i < 4; ++i) {
        Node3D& stone = meshNode(
            root,
            "Stone " + std::to_string(i + 1),
            builtin::kSphereMesh,
            assets.stoneMaterial,
            {-3.0f + static_cast<float>(i) * 0.8f, 0.3f, 11.0f}
        );
        stone.transform().setScale(Vec3(0.3f));
        stone.addComponent<RigidBody>().setMass(1.0f);
        stone.addComponent<SphereCollider>();
        stone.addComponent<Interactable>().setPrompt("showcase.prompt.pickUp");
        generator.script(stone, "Carriable");
        generator.script(stone, "NoisyImpact");
    }

    // Стражники: одно дерево, свои посты (BlackboardPoints).
    const ResourceId guardTree = writeGuardTree(generator);
    Node& posts = at(root, "Guard Posts", Vec3(0.0f));
    const auto post = [&](const std::string& name, const Vec3& position) -> Node3D& {
        return at(posts, name, position);
    };
    int guards = 0;
    for (const auto& [from, to] : std::vector<std::pair<Vec3, Vec3>>{
             {{-12.0f, 0.0f, -3.0f}, {12.0f, 0.0f, -3.0f}},
             {{-13.0f, 0.0f, -12.0f}, {-5.0f, 0.0f, -16.0f}},
             {{7.0f, 0.0f, -11.0f}, {13.0f, 0.0f, -16.0f}},
         }) {
        const std::string name = "Guard " + std::to_string(++guards);
        Node3D& a = post(name + " Post A", from);
        Node3D& b = post(name + " Post B", to);
        Node3D& guard = addBrawlerDummy(generator, scene, root, name, from, a);
        auto& walker = guard.addComponent<NavigationAgent>();
        walker.speed = 2.4f;
        walker.stoppingDistance = 1.0f;
        auto& eyes = guard.addComponent<Perception>();
        eyes.faction = kGuardFaction;
        eyes.sightRange = 12.0f;
        eyes.sightAngle = 110.0f;
        eyes.noticeSeconds = 0.6f;
        eyes.targetKey = "target";
        eyes.lastKnownKey = "lastSeen";
        eyes.heardKey = "heard";
        guard.addComponent<BehaviorAgent>().tree = {guardTree};
        auto& points = generator.script(guard, "BlackboardPoints");
        REQUIRE(setProperty(
            points,
            "keys",
            PropertyValue{ListValue{.items = {std::string("postA"), std::string("postB")}}},
            generator.registry
        ));
        REQUIRE(setProperty(
            points,
            "points",
            PropertyValue{ListValue{.items = {NodeRef{a.id()}, NodeRef{b.id()}}}},
            generator.registry
        ));
        generator.script(
            guard,
            "MeleeFighter",
            {{"punch", ResourceRef{assets.dummyAnimations.at("Punch")}},
             {"hit", ResourceRef{assets.dummyAnimations.at("Hit")}},
             {"chest", NodeRef{guard.find("Dummy/Hips/Spine/Chest")->id()}},
             {"impactSparks", sparksNode},
             {"damage", 20.0f}}
        );
    }

    // Загон с морковкой.
    const Vec3 pen{12.0f, 0.0f, 11.0f};
    for (const auto& [name, offset, size] : std::vector<std::tuple<const char*, Vec3, Vec3>>{
             {"Pen Fence North", {0.0f, 0.0f, -5.0f}, {14.0f, 0.6f, 0.15f}},
             {"Pen Fence West North", {-7.0f, 0.0f, -3.25f}, {0.15f, 0.6f, 3.5f}},
             {"Pen Fence West South", {-7.0f, 0.0f, 3.25f}, {0.15f, 0.6f, 3.5f}},
         }) {
        block(region, name, BlockoutKind::Box, size, pen + offset, builtin::kBlockoutDarkMaterial);
    }
    constexpr float kPenLedge = 1.0f;
    block(
        region,
        "Pen Ledge",
        BlockoutKind::Box,
        {4.0f, kPenLedge, 3.0f},
        pen + Vec3(4.5f, 0.0f, -3.0f),
        builtin::kBlockoutGreyMaterial
    );
    block(
        region,
        "Pen Stairs",
        BlockoutKind::Ramp,
        {2.0f, kPenLedge, 2.5f},
        pen + Vec3(1.5f, 0.0f, -3.0f),
        builtin::kBlockoutGreyMaterial
    )
        .transform()
        .setRotation(Quat(glm::radians(Vec3(0.0f, -90.0f, 0.0f))));
    for (const float side : {-0.4f, 0.4f}) {
        meshNode(
            root,
            "Pen Ladder Rail",
            builtin::kCubeMesh,
            assets.crateMaterial,
            pen + Vec3(4.5f + side, kPenLedge * 0.5f, -1.45f)
        )
            .transform()
            .setScale({0.06f, kPenLedge, 0.06f});
    }
    auto& ladder = region.addChild<NavigationLink3D>("Pen Ladder");
    ladder.transform().setPosition(pen + Vec3(4.5f, 0.0f, -0.7f));
    ladder.end = {0.0f, kPenLedge, -1.6f};
    ladder.kind = NavigationLinkKind::Climb;
    ladder.speed = 1.0f;
    Node3D& swamp = block(
        region,
        "Pen Swamp",
        BlockoutKind::Box,
        {3.0f, 0.05f, 3.0f},
        pen + Vec3(-2.0f, 0.0f, 1.5f),
        assets.swampMaterial
    );
    swamp.addComponent<NavigationSurface>().area = kSwampArea;
    Node3D& crate = placePrefab(scene, root, assets.crate, pen + Vec3(1.5f, 0.5f, 2.5f));
    crate.addComponent<NavigationObstacle>();

    Node3D&
        carrot = meshNode(root, "Carrot", builtin::kCylinderMesh, assets.carrotMaterial, pen + Vec3(-5.0f, 0.3f, 3.5f));
    carrot.transform().setScale({0.12f, 0.45f, 0.12f});
    carrot.addComponent<RigidBody>().setMass(0.3f);
    carrot.addComponent<CylinderCollider>();
    carrot.addComponent<Interactable>().setPrompt("showcase.prompt.pickUp");
    carrot.addComponent<Perceivable>().faction = kFoodFaction;
    generator.script(carrot, "Carriable");
    generator.script(carrot, "Bait");
    hint(generator, root, "Carrot Hint", pen + Vec3(-5.0f, 0.0f, 3.5f), {4.0f, 3.0f, 3.0f}, "showcase.hint.carrot");

    const std::array<Vec3, 3> spots{
        worldOf(area, pen + Vec3(-3.5f, 0.0f, -2.5f)),
        worldOf(area, pen + Vec3(3.0f, 0.0f, 3.0f)),
        worldOf(area, pen + Vec3(-4.5f, 0.0f, 3.5f))
    };
    const ResourceId followerTree = writeFollowerTree(generator, spots);
    for (int i = 0; i < 4; ++i) {
        Node3D& follower = placePrefab(
            scene,
            root,
            assets.dummy,
            pen + Vec3(-3.0f + static_cast<float>(i) * 1.5f, 0.0f, 0.0f)
        );
        follower.setName("Follower " + std::to_string(i + 1));
        follower.addComponent<CharacterController>();
        auto& walker = follower.addComponent<NavigationAgent>();
        walker.speed = kDummyWalkSpeed;
        walker.stoppingDistance = 1.3f;
        addDummyAnimator(generator, follower);
        auto& eyes = follower.addComponent<Perception>();
        eyes.faction = kFollowerFaction;
        eyes.sightRange = 12.0f;
        eyes.sightAngle = 300.0f;
        eyes.noticeSeconds = 0.2f;
        eyes.targetAttitude = Attitude::Friendly;
        eyes.targetKey = "carrot";
        eyes.lastKnownKey = "lastCarrot";
        follower.addComponent<BehaviorAgent>().tree = {followerTree};
    }

    bakeInto(generator, scene, region, kAiYardMap);
}

void buildWorkshop(const Generator& generator, Scene& scene, Node3D& area, const PlayerRigs& rigs)
{
    const Assets& assets = generator.assets;
    Node& root = area;
    // Пасмурно: холоднее и чуть бледнее.
    PostProcessSettings& frameLook = areaLook(area, kSmallArea);
    frameLook.set(&PostProcessEffects::colorGrading, &ColorGrading::enabled, true);
    frameLook.set(&PostProcessEffects::colorGrading, &ColorGrading::temperature, -12.0f);
    frameLook.set(&PostProcessEffects::colorGrading, &ColorGrading::saturation, 0.9f);
    areaFloor(area, kSmallArea);
    hint(generator, root, "Workshop Hint", {0.0f, 0.0f, 8.0f}, {6.0f, 3.0f, 6.0f}, "showcase.hint.workshop");

    // Перекладина и верёвка из построителя цепей редактора с фонарём на конце.
    block(root, "Beam", BlockoutKind::Box, {6.0f, 0.3f, 0.3f}, {-6.0f, 5.0f, 0.0f}, builtin::kBlockoutDarkMaterial);
    // Плафон светится сам: свет фонаря под дневным солнцем почти не виден,
    // как у настоящего, а светящийся шар - виден.
    Node3D& lantern = meshNode(root, "Lantern", builtin::kSphereMesh, assets.lampGlowMaterial, {-6.0f, 1.6f, 0.0f});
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
        placePrefab(
            scene,
            root,
            assets.ball,
            {7.0f + static_cast<float>(i) * 1.5f, 3.0f + static_cast<float>(i) * 1.5f, -8.0f}
        )
            .setName("Ball " + std::to_string(i + 1));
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
    watch.setTarget({scene.root()->find("Player")->id()});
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
    // Шнур от верха лампы до крепления - её узел, поэтому качается с ней.
    meshNode(lamp, "Cord", builtin::kCylinderMesh, builtin::kBlockoutDarkMaterial, {0.0f, 1.55f, 0.0f})
        .transform()
        .setScale({0.06f, 2.1f, 0.06f});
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
    // Руки от первого лица и вспышка ударов - одни на оба ринга.
    Camera3D& arms = addArms(generator, scene, rigs);
    auto& sparks = addEmitter(root, "Punch Sparks", assets.punchImpact, Vec3(0.0f, -5.0f, 0.0f));
    sparks.setPlayOnStart(false);
    const NodeRef sparksNode{sparks.owner()->id()};
    addBoxingRing(generator, rigs, arms, sparksNode, area, {-12.0f, 0.0f, 9.0f});
    addFighterRing(generator, rigs, arms, sparksNode, area, {-12.0f, 0.0f, 2.5f});
}

void buildSunset(const Generator& generator, Scene& scene)
{
    const Assets& assets = generator.assets;
    editor::buildNewScene(scene, "Sunset");
    Node& root = *scene.root();
    // Закат под дождём: тёплый и контрастный, края темнее, дымка дождя в
    // воздухе (в ней виден конус прожектора), на солнце - блики, капли на
    // объективе и лучи.
    PostProcessSettings& frameLook = sceneLook(generator, scene);
    frameLook.set(&PostProcessEffects::colorGrading, &ColorGrading::enabled, true);
    frameLook.set(&PostProcessEffects::colorGrading, &ColorGrading::temperature, 8.0f);
    frameLook.set(&PostProcessEffects::colorGrading, &ColorGrading::contrast, 1.08f);
    frameLook.set(&PostProcessEffects::colorGrading, &ColorGrading::saturation, 1.1f);
    frameLook.set(&PostProcessEffects::vignette, &Vignette::enabled, true);
    frameLook.set(&PostProcessEffects::vignette, &Vignette::intensity, 0.3f);
    frameLook.set(&PostProcessEffects::volumetricFog, &VolumetricFog::density, 0.003f);
    frameLook.set(&PostProcessEffects::lensFlare, &LensFlare::enabled, true);
    frameLook.set(&PostProcessEffects::lensFlare, &LensFlare::intensity, 0.8f);
    frameLook.set(&PostProcessEffects::lensDirt, &LensDirt::enabled, true);
    frameLook.set(&PostProcessEffects::lensDirt, &LensDirt::intensity, 1.5f);
    frameLook.set(&PostProcessEffects::lightShafts, &LightShafts::intensity, 1.0f);
    // Солнце у горизонта впереди игрока, сквозь толщу воздуха - рыжее и
    // тусклое; рядом светят факел и прожектор.
    if (auto* sun = dynamic_cast<DirectionalLight3D*>(root.find("Sun"))) {
        sun->transform().setRotation(Quat(glm::radians(Vec3(-8.0f, 160.0f, 0.0f))));
    }
    block(root, "Floor", BlockoutKind::Box, {30.0f, 1.0f, 30.0f}, {0.0f, -1.0f, 0.0f}, builtin::kBlockoutDarkMaterial);
    constexpr int kRocks = 8;
    for (int i = 0; i < kRocks; ++i) {
        const float angle = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(kRocks);
        Node3D& rock = placePrefab(scene, root, assets.rock, {std::cos(angle) * 11.0f, 0.0f, std::sin(angle) * 11.0f});
        rock.setName("Rock " + std::to_string(i + 1));
        rock.getComponent<BlockoutShape>()->setRadius(1.0f + static_cast<float>(i % 3) * 0.4f);
        rock.getComponent<BlockoutShape>()->setHeight(3.0f + static_cast<float>(i % 4));
    }
    addEmitter(root, "Rain", assets.rain, {0.0f, 12.0f, 0.0f});
    // Дымка дождя у земли гуще: в ней виден свет факела и прожектора.
    auto& haze = at(root, "Ground Haze", {0.0f, 0.5f, 0.0f}).addComponent<FogVolume>();
    haze.shape = {.type = ZoneShapeType::Box, .size = {30.0f, 3.0f, 30.0f}, .blendDistance = 3.0f};
    haze.density = 0.01f;
    haze.noiseStrength = 0.5f;
    haze.wind = {1.0f, 0.0f, 0.5f};
    Node3D& torch = at(root, "Torch", {3.0f, 0.0f, 0.0f});
    addEmitter(torch, "Flames", assets.flames, {0.0f, 1.45f, 0.0f});
    static_cast<Node3D*>(torch.find("Flames"))->transform().setScale(Vec3(0.5f));
    auto& light = at<PointLight3D>(torch, "Torch Light", {0.0f, 2.0f, 0.0f});
    light.setColor({1.0f, 0.6f, 0.25f});
    light.setIntensity(500.0f);
    light.setRange(9.0f);
    light.setShadows(ShadowMode::Soft);
    generator.script(light, "Flicker");
    meshNode(torch, "Pole", builtin::kCylinderMesh, builtin::kBlockoutDarkMaterial, {0.0f, 0.7f, 0.0f})
        .transform()
        .setScale({0.1f, 0.7f, 0.1f});

    // Шум дождя - фон на всю сцену.
    auto& rainSound = at(root, "Rain Sound", Vec3(0.0f)).addComponent<AmbientZone>();
    rainSound.clip = generator.sound("Rain");
    rainSound.shape.type = ZoneShapeType::Global;
    rainSound.volume = 0.35f;
    // Гроза вдали: вспыхивает солнце, гром приходит позже и глухим.
    Node* sun = root.find("Sun");
    REQUIRE(sun);
    generator.script(
        at(root, "Storm", Vec3(0.0f)),
        "Thunder",
        {{"sound", ResourceRef{generator.sound("Thunder").id}}, {"light", NodeRef{sun->id()}}, {"interval", 15.0f}}
    );

    auto& spot = at<SpotLight3D>(root, "Searchlight", {8.0f, 5.0f, 6.0f});
    spot.transform().setRotation(Quat(glm::radians(Vec3(-35.0f, 40.0f, 0.0f))));
    spot.setColor({0.9f, 0.95f, 1.0f});
    spot.setIntensity(6000.0f);
    spot.setRange(20.0f);
    spot.setOuterAngleDegrees(25.0f);

    addPlayer(generator, scene, {0.0f, 0.1f, 5.0f});
    addPortal(generator, root, {0.0f, 0.0f, 9.0f}, assets.world, "showcase.hint.back", kFromSunset);
    hint(generator, root, "Sunset Hint", {0.0f, 0.0f, 5.0f}, {6.0f, 3.0f, 6.0f}, "showcase.hint.sunset");
    hint(generator, root, "Sunset Look Hint", {0.0f, 0.0f, 0.0f}, {6.0f, 3.0f, 4.0f}, "showcase.hint.sunsetLook");
}

// Будки галереи вида: ряд вдоль X, открытой стороной к игроку (+Z).
constexpr float kBoothWidth = 6.0f;
constexpr float kBoothDepth = 6.0f;
constexpr float kBoothHeight = 3.0f;
constexpr float kBoothZ = -4.0f;
constexpr float kBoothStep = 7.0f;
// Камера третьего лица стоит позади игрока: объём открытой будки тянется
// вперёд на столько, чтобы камера была в нём, пока игрок в будке.
constexpr float kCameraReach = 5.0f;

// Будка: пол, три стены (у закрытой - ещё передняя с дверью и крыша),
// подсказка и объём постобработки, который меняет вид в ней.
PostProcessVolume& lookBooth(
    const Generator& generator,
    Node& root,
    const std::string& name,
    int slot,
    const char* text,
    const PlayerRigs* closed = nullptr
)
{
    Node3D& booth = at(root, name, {static_cast<float>(slot) * kBoothStep, 0.0f, kBoothZ});
    const ResourceId wall = builtin::kBlockoutWallMaterial;
    const float halfWidth = kBoothWidth * 0.5f;
    const float halfDepth = kBoothDepth * 0.5f;
    block(booth, "Back", BlockoutKind::Box, {kBoothWidth, kBoothHeight, 0.3f}, {0.0f, 0.0f, -halfDepth}, wall);
    block(booth, "Left", BlockoutKind::Box, {0.3f, kBoothHeight, kBoothDepth}, {-halfWidth, 0.0f, 0.0f}, wall);
    block(booth, "Right", BlockoutKind::Box, {0.3f, kBoothHeight, kBoothDepth}, {halfWidth, 0.0f, 0.0f}, wall);
    hint(generator, booth, name + " Hint", Vec3(0.0f), {kBoothWidth - 0.6f, kBoothHeight, kBoothDepth}, text);
    Vec3 volumeSize{kBoothWidth, kBoothHeight * 2.0f, kBoothDepth + kCameraReach};
    Vec3 volumeCenter{0.0f, 0.0f, kCameraReach * 0.5f};
    if (closed) {
        // Внутри закрытой - вид от первого лица: камера не упирается в стены.
        constexpr float kDoor = 1.6f;
        const float side = (kBoothWidth - kDoor) * 0.5f;
        block(
            booth,
            "Front Left",
            BlockoutKind::Box,
            {side, kBoothHeight, 0.3f},
            {-(kDoor + side) * 0.5f, 0.0f, halfDepth},
            wall
        );
        block(
            booth,
            "Front Right",
            BlockoutKind::Box,
            {side, kBoothHeight, 0.3f},
            {(kDoor + side) * 0.5f, 0.0f, halfDepth},
            wall
        );
        block(booth, "Lintel", BlockoutKind::Box, {kDoor, 0.8f, 0.3f}, {0.0f, kBoothHeight - 0.8f, halfDepth}, wall);
        cameraZone(
            generator,
            booth,
            name + " First Person",
            {kBoothWidth - 0.6f, kBoothHeight, kBoothDepth - 0.6f},
            *closed,
            *closed->first
        );
        volumeSize = {kBoothWidth, kBoothHeight, kBoothDepth};
        volumeCenter = {0.0f, kBoothHeight * 0.5f, 0.0f};
    }
    auto& volume = at(booth, "Look", volumeCenter).addComponent<PostProcessVolume>();
    volume.shape = {.type = ZoneShapeType::Box, .size = volumeSize, .blendDistance = 1.0f};

    return volume;
}

// Галерея вида: в каждой будке объём постобработки показывает одно: затенение
// окружением, глубину резкости, мультяшный вид, ретро, нуар, туман в
// комнате, отражённый свет.
void buildLooks(const Generator& generator, Scene& scene, Node3D& area, const PlayerRigs& rigs)
{
    const Assets& assets = generator.assets;
    Node& root = area;
    areaFloor(area, kLooksArea);
    auto* player = dynamic_cast<Node3D*>(scene.root()->find("Player"));
    REQUIRE(player);
    hint(generator, root, "Looks Hint", {0.0f, 0.0f, 8.0f}, {6.0f, 3.0f, 4.0f}, "showcase.hint.looks");

    // Затенение окружением вдвое сильнее обычного: ящики в углу и у стен.
    PostProcessVolume& occlusion = lookBooth(generator, root, "Occlusion", -3, "showcase.hint.lookOcclusion");
    occlusion.settings.set(&PostProcessEffects::ambientOcclusion, &AmbientOcclusion::intensity, 2.0f);
    occlusion.settings.set(&PostProcessEffects::ambientOcclusion, &AmbientOcclusion::radius, 1.5f);
    for (int i = 0; i < 5; ++i) {
        auto* crate = dynamic_cast<Node3D*>(scene.instantiate(Ref<Prefab>{assets.crate}, *root.find("Occlusion")));
        REQUIRE(crate);
        crate->setName("Crate " + std::to_string(i + 1));
        crate->transform().setPosition(
            {-2.0f + static_cast<float>(i % 3) * 1.02f, 0.5f + static_cast<float>(i / 3), -2.3f}
        );
    }

    // Глубина резкости с фокусом на игроке: столбы позади размыты.
    PostProcessVolume& focus = lookBooth(generator, root, "Focus", -2, "showcase.hint.lookFocus");
    focus.settings.set(&PostProcessEffects::depthOfField, &DepthOfField::enabled, true);
    focus.settings.set(&PostProcessEffects::depthOfField, &DepthOfField::focusNode, NodeRef{player->id()});
    focus.settings.set(&PostProcessEffects::depthOfField, &DepthOfField::aperture, 1.0f);
    // Датчик втрое больше полного кадра: при том же угле обзора объектив
    // длиннее и размывает сильнее, как у камеры для портретов.
    focus.settings.set(&PostProcessEffects::depthOfField, &DepthOfField::sensorHeight, 72.0f);
    for (int i = 0; i < 3; ++i) {
        block(
            *root.find("Focus"),
            "Column " + std::to_string(i + 1),
            BlockoutKind::Cylinder,
            {0.5f, 2.5f, 0.5f},
            {-1.8f + static_cast<float>(i) * 1.8f, 0.0f, -2.5f + static_cast<float>(i) * 0.4f},
            builtin::kBlockoutBlueMaterial
        );
    }

    // Мультяшный вид: шары с материалами Toon и контур всего кадра.
    PostProcessVolume& toon = lookBooth(generator, root, "Toon", -1, "showcase.hint.lookToon");
    toon.settings.set(&PostProcessEffects::outline, &Outline::enabled, true);
    toon.settings.set(&PostProcessEffects::outline, &Outline::width, 2);
    toon.settings.set(&PostProcessEffects::colorGrading, &ColorGrading::enabled, true);
    toon.settings.set(&PostProcessEffects::colorGrading, &ColorGrading::saturation, 1.25f);
    for (std::size_t i = 0; i < assets.toonMaterials.size(); ++i) {
        Node3D& ball = meshNode(
            *root.find("Toon"),
            "Toon Ball " + std::to_string(i + 1),
            builtin::kSphereMesh,
            assets.toonMaterials[i],
            {-1.8f + static_cast<float>(i) * 1.8f, 0.6f, -1.5f}
        );
        ball.transform().setScale(Vec3(1.2f));
    }

    // Ретро: крупные пиксели и мало цветов.
    PostProcessVolume& retro = lookBooth(generator, root, "Retro", 0, "showcase.hint.lookRetro");
    retro.settings.set(&PostProcessEffects::pixelate, &Pixelate::enabled, true);
    retro.settings.set(&PostProcessEffects::pixelate, &Pixelate::size, 4);
    retro.settings.set(&PostProcessEffects::posterize, &Posterize::enabled, true);
    retro.settings.set(&PostProcessEffects::posterize, &Posterize::bands, 5);
    addCoins(generator, *root.find("Retro"), {-2.0f, 0.0f, -1.0f}, {1.0f, 0.0f, 0.0f}, 5);

    // Нуар: без цвета, контрастно, тёмные края, зерно плёнки, кайма объектива.
    PostProcessVolume& noir = lookBooth(generator, root, "Noir", 1, "showcase.hint.lookNoir");
    noir.settings.set(&PostProcessEffects::colorGrading, &ColorGrading::enabled, true);
    noir.settings.set(&PostProcessEffects::colorGrading, &ColorGrading::saturation, 0.0f);
    noir.settings.set(&PostProcessEffects::colorGrading, &ColorGrading::contrast, 1.35f);
    noir.settings.set(&PostProcessEffects::vignette, &Vignette::enabled, true);
    noir.settings.set(&PostProcessEffects::vignette, &Vignette::intensity, 0.5f);
    noir.settings.set(&PostProcessEffects::filmGrain, &FilmGrain::enabled, true);
    noir.settings.set(&PostProcessEffects::filmGrain, &FilmGrain::intensity, 0.4f);
    noir.settings.set(&PostProcessEffects::chromaticAberration, &ChromaticAberration::enabled, true);
    placePrefab(scene, *root.find("Noir"), assets.rock, {1.5f, 0.0f, -1.5f}).setName("Statue");

    // Туман в закрытой комнате: конус лампы виден в воздухе, туман клубится.
    // Свет неба в тумане не знает о стенах: в закрытой комнате его доля 0,
    // туман светит только лампа.
    PostProcessVolume& fogLook = lookBooth(generator, root, "Fog Room", 2, "showcase.hint.lookFog", &rigs);
    fogLook.settings.set(&PostProcessEffects::volumetricFog, &VolumetricFog::skyLight, 0.0f);
    Node3D& fogRoom = *static_cast<Node3D*>(root.find("Fog Room"));
    block(
        fogRoom,
        "Roof",
        BlockoutKind::Box,
        {kBoothWidth + 0.6f, 0.3f, kBoothDepth + 0.6f},
        {0.0f, kBoothHeight, 0.0f},
        builtin::kBlockoutDarkMaterial
    );
    auto& fog = at(fogRoom, "Fog", {0.0f, kBoothHeight * 0.5f, 0.0f}).addComponent<FogVolume>();
    fog.shape = {.type = ZoneShapeType::Box, .size = {kBoothWidth, kBoothHeight, kBoothDepth}, .blendDistance = 0.5f};
    fog.density = 0.06f;
    fog.noiseStrength = 0.6f;
    fog.wind = {0.3f, 0.0f, 0.0f};
    auto& lamp = at<SpotLight3D>(fogRoom, "Lamp", {0.0f, kBoothHeight - 0.3f, -1.0f});
    lamp.transform().setRotation(Quat(glm::radians(Vec3(-90.0f, 0.0f, 0.0f))));
    lamp.setColor({1.0f, 0.85f, 0.6f});
    lamp.setIntensity(20000.0f);
    lamp.setRange(6.0f);
    lamp.setOuterAngleDegrees(35.0f);
    lamp.setShadows(ShadowMode::Soft);
    block(fogRoom, "Table", BlockoutKind::Box, {1.2f, 0.8f, 0.8f}, {0.0f, 0.0f, -1.0f}, builtin::kBlockoutDarkMaterial);
    // Своя частая сетка GI: свет неба не затекает сквозь стены, комнату
    // светит только лампа.
    roomGi(at(fogRoom, "Bounced Light", {0.0f, kBoothHeight * 0.5f, 0.0f}), {kBoothWidth, kBoothHeight, kBoothDepth});

    // Отражённый свет: ламп нет, солнце через щель в крыше отражается от пола
    // и красной стены и освещает всю комнату, подкрашивая её красным.
    lookBooth(generator, root, "Light Room", 3, "showcase.hint.lookLight", &rigs);
    Node3D& lightRoom = *static_cast<Node3D*>(root.find("Light Room"));
    constexpr float kSkylight = 1.2f;
    const float roofPart = (kBoothWidth + 0.6f - kSkylight) * 0.5f;
    block(
        lightRoom,
        "Roof West",
        BlockoutKind::Box,
        {roofPart, 0.3f, kBoothDepth + 0.6f},
        {-(kSkylight + roofPart) * 0.5f, kBoothHeight, 0.0f},
        builtin::kBlockoutDarkMaterial
    );
    block(
        lightRoom,
        "Roof East",
        BlockoutKind::Box,
        {roofPart, 0.3f, kBoothDepth + 0.6f},
        {(kSkylight + roofPart) * 0.5f, kBoothHeight, 0.0f},
        builtin::kBlockoutDarkMaterial
    );
    block(
        lightRoom,
        "Red Wall",
        BlockoutKind::Box,
        {0.1f, kBoothHeight, kBoothDepth - 0.4f},
        {-kBoothWidth * 0.5f + 0.25f, 0.0f, 0.0f},
        builtin::kBlockoutRedMaterial
    );
    roomGi(at(lightRoom, "Bounced Light", {0.0f, kBoothHeight * 0.5f, 0.0f}), {kBoothWidth, kBoothHeight, kBoothDepth});
}

// Блок блокаута, коллайдер которого из физического материала surface.
Node3D& surface(
    Node& parent,
    const std::string& name,
    const Vec3& size,
    const Vec3& position,
    ResourceId material,
    ResourceId surfaceMaterial
)
{
    Node3D& node = block(parent, name, BlockoutKind::Box, size, position, material);
    node.getComponent<MeshCollider>()->setMaterial({surfaceMaterial});

    return node;
}

// Шарик-метка звука: виден издалека и светится.
void marker(const Generator& generator, Node3D& node, float size, const Vec3& color)
{
    meshNode(node, "Marker", builtin::kSphereMesh, generator.assets.coinMaterial, Vec3(0.0f))
        .transform()
        .setScale(Vec3(size));
    auto& glow = at<PointLight3D>(node, "Glow", Vec3(0.0f));
    glow.setColor(color);
    glow.setIntensity(60.0f);
    glow.setRange(4.0f);
}

// Пробы звука пещеры, запечённые по её стенам, - в файл рядом со сценой.
void bakeGladeProbes(const Generator& generator, Scene& scene, AcousticProbes& probes)
{
    EngineServices& services = generator.services;
    services.audio().start();
    const Acoustics& acoustics = services.audio().acoustics();
    REQUIRE(acoustics.ready());
    PhysicsWorld& physics = *scene.system<PhysicsWorld>();
    const LayerMask layers = AudioSettings{}.occlusionLayers();
    // Запрос строит тела редактируемой сцены на местах их узлов.
    physics.raycast(Vec3(0.0f, 10.0f, 0.0f), Vec3(0.0f, -1.0f, 0.0f), 1.0f);
    AcousticSceneData geometry = buildAcousticScene(acoustics, [&](const auto& visit) {
        physics.forEachStaticTriangle(layers, visit);
    });
    std::vector<ProbePoint> points = placeProbes(acoustics, geometry, {probes.volume(), probes.spacing, probes.height});
    dropProbesInside(points, physics, layers);
    const std::atomic<bool> cancel{false};
    auto data = bakeAcousticProbes(acoustics, geometry, points, cancel);
    geometry.release();
    REQUIRE(data);
    REQUIRE(writeAcousticProbeFile(kShowcase / kGladeProbes, *data));
    probes.data = Ref<AcousticProbesAsset>{generator.add(kGladeProbes)};
}

// Звуковая поляна: лес, ручей, источники для обхода, гром, стены из разных
// материалов, деревянный дом, каменная пещера с тоннелем, бассейн и толпа
// тонов. У каждого места подсказка: что слушать.
void buildGlade(const Generator& generator, Scene& scene)
{
    const Assets& assets = generator.assets;
    editor::buildNewScene(scene, "Glade");
    Node& root = *scene.root();
    // Утро: теплее.
    PostProcessSettings& frameLook = sceneLook(generator, scene);
    frameLook.set(&PostProcessEffects::colorGrading, &ColorGrading::enabled, true);
    frameLook.set(&PostProcessEffects::colorGrading, &ColorGrading::temperature, 10.0f);
    const ResourceId green = builtin::kBlockoutGreenMaterial;

    // Земля из травы с ямой бассейна x 13..19, z -25..-19; толща 3 м - стенки ямы.
    surface(root, "Ground West", {53.0f, 3.0f, 80.0f}, {-13.5f, -3.0f, 0.0f}, green, assets.grass);
    surface(root, "Ground East", {21.0f, 3.0f, 80.0f}, {29.5f, -3.0f, 0.0f}, green, assets.grass);
    surface(root, "Ground North", {6.0f, 3.0f, 15.0f}, {16.0f, -3.0f, -32.5f}, green, assets.grass);
    surface(root, "Ground South", {6.0f, 3.0f, 59.0f}, {16.0f, -3.0f, 10.5f}, green, assets.grass);

    addPlayer(generator, scene, {0.0f, 0.1f, 20.0f});
    addPortal(generator, root, {0.0f, 0.0f, 24.0f}, assets.world, "showcase.hint.back", kFromGlade);
    hint(generator, root, "Glade Hint", {0.0f, 0.0f, 20.0f}, {6.0f, 3.0f, 4.0f}, "showcase.hint.glade");

    // Лес над всей поляной: ветер и птицы, плоский фон без направления.
    Node3D& forest = at(root, "Forest", Vec3(0.0f));
    for (const auto& [sound, volume] : std::vector<std::pair<const char*, float>>{{"Wind", 0.1f}, {"Birds", 0.07f}}) {
        auto& zone = at(forest, sound, Vec3(0.0f)).addComponent<AmbientZone>();
        zone.clip = generator.sound(sound);
        zone.shape.type = ZoneShapeType::Global;
        zone.volume = volume;
    }

    // Дорожки: доски и камень, по ним шаги звучат иначе, чем по траве.
    surface(root, "Wood Path", {2.0f, 0.05f, 8.0f}, {0.0f, 0.0f, 13.0f}, builtin::kBlockoutOrangeMaterial, assets.wood);
    surface(root, "Stone Path", {2.0f, 0.05f, 8.0f}, {0.0f, 0.0f, 5.0f}, builtin::kBlockoutGreyMaterial, assets.stone);
    hint(generator, root, "Steps Hint", {0.0f, 0.0f, 9.0f}, {3.0f, 3.0f, 14.0f}, "showcase.hint.steps");

    // Ящики со звуком удара.
    for (int i = 0; i < 6; ++i) {
        auto* crate = dynamic_cast<Node3D*>(scene.instantiate(Ref<Prefab>{assets.crate}, root));
        REQUIRE(crate);
        crate->setName("Crate " + std::to_string(i + 1));
        crate->transform().setPosition(
            // Вплотную: с зазором верхние падали бы и стучали с первого кадра.
            {-5.0f + static_cast<float>(i % 3) * 1.05f, 0.5f + static_cast<float>(i / 3), 12.0f}
        );
    }
    hint(generator, root, "Crates Hint", {-4.0f, 0.0f, 13.0f}, {5.0f, 3.0f, 4.0f}, "showcase.hint.crates");

    // Источник, который можно обойти: щелчки легче всего найти на слух.
    AudioSource& pulses = soundAt(generator, root, "Pulses", {8.0f, 1.2f, 14.0f}, "Pulses", 10.0f);
    marker(generator, static_cast<Node3D&>(*pulses.owner()), 0.3f, {1.0f, 0.9f, 0.4f});
    hint(generator, root, "Pulses Hint", {8.0f, 0.0f, 14.0f}, {6.0f, 3.0f, 6.0f}, "showcase.hint.pulses");

    // Динамик: конус смотрит вдоль -Z узла, узел развёрнут к дорожке.
    Node3D& speaker = block(
        root,
        "Speaker",
        BlockoutKind::Box,
        {0.7f, 1.0f, 0.5f},
        {16.0f, 0.0f, 14.0f},
        builtin::kBlockoutDarkMaterial
    );
    speaker.transform().setRotation(Quat(glm::radians(Vec3(0.0f, 180.0f, 0.0f))));
    AudioSource& radio = soundAt(generator, speaker, "Sound", {0.0f, 0.8f, 0.0f}, "Radio", 10.0f);
    SpatialSound cone = radio.spatialSound();
    cone.coneInnerAngle = 60.0f;
    cone.coneOuterAngle = 140.0f;
    cone.coneOuterVolume = 0.12f;
    radio.setSpatialSound(cone);
    hint(generator, root, "Speaker Hint", {16.0f, 0.0f, 14.0f}, {6.0f, 3.0f, 6.0f}, "showcase.hint.speaker");

    // Гудящий шар на вращающейся опоре: 11 м/с, допплер слышен.
    Node3D& pivot = at(root, "Doppler", {26.0f, 1.5f, 2.0f});
    pivot.addComponent<Rotator>().setSpeed(90.0f);
    AudioSource& hum = soundAt(generator, pivot, "Ball", {7.0f, 0.0f, 0.0f}, "Hum", 22.0f);
    hum.setVolume(0.35f);
    marker(generator, static_cast<Node3D&>(*hum.owner()), 0.5f, {0.4f, 0.7f, 1.0f});
    hint(generator, root, "Doppler Hint", {26.0f, 0.0f, 10.0f}, {8.0f, 3.0f, 4.0f}, "showcase.hint.doppler");

    // Ручей: полоса воды и зона фона с мягким краем.
    // Вода - плоская сетка пруда 12x12 м: у сплюснутого куба волны шли бы и
    // по нижней грани, и воды было бы два слоя.
    meshNode(root, "Stream", assets.pondMesh, assets.waterMaterial, {-26.0f, 0.1f, 0.0f})
        .transform()
        .setScale({2.0f / 12.0f, 1.0f, 30.0f / 12.0f});
    auto& stream = at(root, "Stream Sound", {-26.0f, 0.0f, 0.0f}).addComponent<AmbientZone>();
    stream.clip = generator.sound("Stream");
    stream.volume = 0.5f;
    stream.shape.type = ZoneShapeType::Box;
    stream.shape.size = {3.0f, 4.0f, 30.0f};
    stream.shape.blendDistance = 10.0f;
    hint(generator, root, "Stream Hint", {-22.0f, 0.0f, 6.0f}, {6.0f, 3.0f, 6.0f}, "showcase.hint.stream");

    // Три стены из разных материалов, за каждой радио.
    for (const auto& [name, x, material, color] : std::vector<std::tuple<const char*, float, ResourceId, ResourceId>>{
             {"Wood", 8.0f, assets.wood, builtin::kBlockoutOrangeMaterial},
             {"Stone", 18.0f, assets.stone, builtin::kBlockoutGreyMaterial},
             {"Glass", 28.0f, assets.glass, builtin::kBlockoutBlueMaterial},
         }) {
        const std::string wall = std::string(name) + " Wall";
        surface(root, wall, {5.0f, 3.0f, 0.3f}, {x, 0.0f, -6.0f}, color, material);
        AudioSource& behind = soundAt(generator, root, wall + " Radio", {x, 1.0f, -8.0f}, "Radio", 7.0f);
        behind.setVolume(0.8f);
        meshNode(root, wall + " Box", builtin::kCubeMesh, builtin::kBlockoutDarkMaterial, {x, 0.5f, -8.0f})
            .transform()
            .setScale(Vec3(0.5f));
    }
    hint(generator, root, "Walls Hint", {18.0f, 0.0f, -3.0f}, {26.0f, 3.0f, 3.0f}, "showcase.hint.walls");

    // Деревянный дом: радио внутри, часы - его фон, закрывающий лес.
    Node3D& house = at(root, "House", {-14.0f, 0.0f, -14.0f});
    const ResourceId plank = builtin::kBlockoutWallMaterial;
    surface(house, "Floor", {7.0f, 0.05f, 7.0f}, Vec3(0.0f), builtin::kBlockoutOrangeMaterial, assets.wood);
    surface(house, "Back", {7.0f, 3.0f, 0.3f}, {0.0f, 0.0f, -3.5f}, plank, assets.wood);
    surface(house, "Left", {0.3f, 3.0f, 7.0f}, {-3.5f, 0.0f, 0.0f}, plank, assets.wood);
    surface(house, "Right", {0.3f, 3.0f, 7.0f}, {3.5f, 0.0f, 0.0f}, plank, assets.wood);
    surface(house, "Front Left", {2.5f, 3.0f, 0.3f}, {-2.25f, 0.0f, 3.5f}, plank, assets.wood);
    surface(house, "Front Right", {2.5f, 3.0f, 0.3f}, {2.25f, 0.0f, 3.5f}, plank, assets.wood);
    surface(house, "Lintel", {2.0f, 0.8f, 0.3f}, {0.0f, 2.2f, 3.5f}, plank, assets.wood);
    surface(house, "Roof", {7.6f, 0.3f, 7.6f}, {0.0f, 3.0f, 0.0f}, builtin::kBlockoutRedMaterial, assets.wood);
    block(house, "Table", BlockoutKind::Box, {1.2f, 0.8f, 0.8f}, {-1.5f, 0.0f, -2.0f}, builtin::kBlockoutDarkMaterial);
    AudioSource& houseRadio = soundAt(generator, house, "Radio", {-1.5f, 1.0f, -2.0f}, "Radio", 14.0f);
    houseRadio.setVolume(0.5f);
    auto& clock = at(house, "Clock", {0.0f, 0.0f, 0.0f}).addComponent<AmbientZone>();
    clock.clip = generator.sound("Clock");
    clock.shape.type = ZoneShapeType::Box;
    clock.shape.size = {6.6f, 3.0f, 6.6f};
    clock.shape.blendDistance = 0.5f;
    clock.priority = 1;
    auto& lamp = at<PointLight3D>(house, "Lamp", {0.0f, 2.5f, 0.0f});
    lamp.setColor({1.0f, 0.8f, 0.55f});
    lamp.setIntensity(150.0f);
    lamp.setRange(7.0f);
    indoorLook(house, {7.0f, 3.0f, 7.0f});
    hint(generator, house, "House Hint", Vec3(0.0f), {6.6f, 3.0f, 6.6f}, "showcase.hint.house");
    hint(generator, house, "House Outside Hint", {0.0f, 0.0f, -6.0f}, {8.0f, 3.0f, 4.0f}, "showcase.hint.houseOutside");

    // Каменная пещера: зал x -7..7, z -9..9, высота 6, вход с юга; из
    // западной стены тоннель уходит на запад и поворачивает на юг, в его
    // конце колокол.
    Node3D& cave = at(root, "Cave", {0.0f, 0.0f, -32.0f});
    const ResourceId rock = builtin::kBlockoutDarkMaterial;
    const auto wall = [&](const char* name, const Vec3& size, const Vec3& position) {
        surface(cave, name, size, position, rock, assets.stone);
    };
    wall("Floor", {14.0f, 0.2f, 18.0f}, {0.0f, -0.15f, 0.0f});
    wall("Back", {14.6f, 6.0f, 0.6f}, {0.0f, 0.0f, -9.3f});
    wall("East", {0.6f, 6.0f, 18.0f}, {7.3f, 0.0f, 0.0f});
    wall("West Back", {0.6f, 6.0f, 1.0f}, {-7.3f, 0.0f, -8.5f});
    wall("West", {0.6f, 6.0f, 14.5f}, {-7.3f, 0.0f, 1.75f});
    wall("West Lintel", {0.6f, 3.0f, 2.5f}, {-7.3f, 3.0f, -6.75f});
    wall("Front West", {5.5f, 6.0f, 0.6f}, {-4.25f, 0.0f, 9.3f});
    wall("Front East", {5.5f, 6.0f, 0.6f}, {4.25f, 0.0f, 9.3f});
    wall("Front Lintel", {3.0f, 3.0f, 0.6f}, {0.0f, 3.0f, 9.3f});
    wall("Roof", {14.6f, 0.6f, 19.2f}, {0.0f, 6.0f, 0.0f});
    wall("Tunnel Floor", {8.0f, 0.2f, 2.5f}, {-11.6f, -0.15f, -6.75f});
    wall("Tunnel North", {8.0f, 3.0f, 0.4f}, {-11.6f, 0.0f, -8.2f});
    wall("Tunnel South", {5.5f, 3.0f, 0.4f}, {-10.35f, 0.0f, -5.3f});
    wall("Tunnel End", {0.4f, 3.0f, 2.9f}, {-15.8f, 0.0f, -6.75f});
    wall("Tunnel Roof", {8.4f, 0.4f, 3.3f}, {-11.6f, 3.0f, -6.75f});
    wall("Bend Floor", {2.5f, 0.2f, 6.5f}, {-14.35f, -0.15f, -2.25f});
    wall("Bend West", {0.4f, 3.0f, 7.0f}, {-15.8f, 0.0f, -2.25f});
    wall("Bend East", {0.4f, 3.0f, 6.5f}, {-12.9f, 0.0f, -2.25f});
    wall("Bend End", {2.9f, 3.0f, 0.4f}, {-14.35f, 0.0f, 1.2f});
    wall("Bend Roof", {3.3f, 0.4f, 6.9f}, {-14.35f, 3.0f, -2.25f});
    // Своя сетка GI пещеры: свет неба не затекает сквозь камень.
    roomGi(at(cave, "Bounced Light", {0.0f, 3.0f, 0.0f}), {14.0f, 6.0f, 18.0f}, 1.5f);
    auto& torch = at<PointLight3D>(cave, "Torch", {0.0f, 4.0f, 0.0f});
    torch.setColor({1.0f, 0.6f, 0.25f});
    torch.setIntensity(400.0f);
    torch.setRange(14.0f);
    torch.setShadows(ShadowMode::Soft);
    generator.script(torch, "Flicker");

    AudioSource& bell = soundAt(generator, cave, "Bell", {-14.35f, 1.5f, 0.0f}, "Bell", 30.0f);
    bell.setVolume(0.6f);
    marker(generator, static_cast<Node3D&>(*bell.owner()), 0.4f, {1.0f, 0.8f, 0.3f});

    auto& echo = at(cave, "Echo", {0.0f, 0.0f, 0.0f}).addComponent<ReverbZone>();
    echo.shape.type = ZoneShapeType::Box;
    echo.shape.size = {14.0f, 6.0f, 18.0f};
    echo.shape.blendDistance = 1.0f;
    echo.priority = 1;
    echo.preset.computed = 0.6f;
    echo.preset.level = 0.5f;
    echo.preset.decay = 3.0f;
    echo.preset.echoLevel = 0.5f;
    echo.preset.echoDelay = 0.35f;
    echo.preset.echoFeedback = 0.35f;
    auto& drips = at(cave, "Drips", Vec3(0.0f)).addComponent<AmbientZone>();
    drips.clip = generator.sound("Drips");
    drips.shape.type = ZoneShapeType::Box;
    drips.shape.size = {14.0f, 6.0f, 18.0f};
    drips.shape.blendDistance = 1.0f;
    drips.priority = 2;

    // Камень для хлопка: E - хлопок, эхо слышно отдельно.
    Node3D& clapper = block(
        cave,
        "Clap Stone",
        BlockoutKind::Box,
        {0.8f, 1.0f, 0.8f},
        {2.0f, 0.0f, 4.0f},
        builtin::kBlockoutGreyMaterial
    );
    auto& clap = at(clapper, "Clap", {0.0f, 1.2f, 0.0f}).addComponent<AudioSource>();
    clap.setClip(generator.sound("Clap"));
    clap.setPlayOnStart(false);
    auto& press = clapper.addComponent<Interactable>();
    press.setPrompt("showcase.prompt.clap");
    connect(press, "onInteract", clap, "play", generator.registry);

    auto& probes = at(cave, "Probes", {-4.25f, 3.0f, 0.0f}).addComponent<AcousticProbes>();
    probes.size = {24.0f, 7.0f, 19.0f};
    hint(generator, cave, "Cave Hint", {0.0f, 0.0f, 7.0f}, {6.0f, 3.0f, 4.0f}, "showcase.hint.soundCave");

    // Бассейн: у дна триггер "под водой", на поверхности брызги.
    meshNode(root, "Water", assets.pondMesh, assets.waterMaterial, {16.0f, -0.35f, -22.0f})
        .transform()
        .setScale({0.5f, 1.0f, 0.5f});
    surface(
        root,
        "Pool Floor",
        {6.0f, 0.3f, 6.0f},
        {16.0f, -2.8f, -22.0f},
        builtin::kBlockoutBlueMaterial,
        assets.stone
    );
    surface(root, "Pool Ramp", {2.0f, 2.5f, 5.0f}, {18.0f, -2.5f, -21.5f}, builtin::kBlockoutGreyMaterial, assets.stone)
        .getComponent<BlockoutShape>()
        ->setKind(BlockoutKind::Ramp);
    Node3D& bottom = at(root, "Underwater", {16.0f, -2.5f, -22.0f});
    trigger(bottom, {5.6f, 0.6f, 5.6f});
    auto* splash = static_cast<Node3D*>(addEmitter(root, "Splash", assets.splash, {16.0f, -0.35f, -22.0f}).owner());
    splash->getComponent<ParticleEmitter>()->setPlayOnStart(false);
    generator.script(
        bottom,
        "Underwater",
        {{"splash", ResourceRef{generator.sound("Splash").id}},
         {"splashEffect", NodeRef{splash->id()}},
         {"surface", -0.35f},
         {"waterSize", Vec3{6.0f, 2.5f, 6.0f}}}
    );
    hint(generator, root, "Pool Hint", {16.0f, 0.0f, -17.0f}, {6.0f, 3.0f, 3.0f}, "showcase.hint.pool");
    // Утренний туман в яме бассейна: клубится и плывёт.
    auto& mist = at(root, "Mist", {16.0f, -1.5f, -22.0f}).addComponent<FogVolume>();
    mist.shape = {.type = ZoneShapeType::Box, .size = {8.0f, 3.0f, 8.0f}, .blendDistance = 2.0f};
    mist.density = 0.06f;
    mist.noiseStrength = 0.7f;
    mist.wind = {0.3f, 0.0f, 0.1f};
    hint(generator, root, "Mist Hint", {16.0f, 0.0f, -14.5f}, {6.0f, 3.0f, 2.0f}, "showcase.hint.mist");

    // Толпа тонов сверх предела голосов.
    Node3D& crowd = at(root, "Crowd", {-14.0f, 1.0f, 12.0f});
    constexpr int kTones = 40;
    for (int i = 0; i < kTones; ++i) {
        const float angle = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(kTones);
        AudioSource& tone = soundAt(
            generator,
            crowd,
            "Tone " + std::to_string(i + 1),
            {std::cos(angle) * 4.0f, 0.0f, std::sin(angle) * 4.0f},
            "Tone",
            8.0f
        );
        tone.setVolume(0.04f);
        tone.setPitch(0.5f + static_cast<float>(i) / static_cast<float>(kTones));
        meshNode(*tone.owner(), "Marker", builtin::kSphereMesh, assets.coinMaterial, Vec3(0.0f))
            .transform()
            .setScale(Vec3(0.15f));
    }
    hint(generator, root, "Crowd Hint", {-14.0f, 0.0f, 12.0f}, {9.0f, 3.0f, 9.0f}, "showcase.hint.crowd");

    bakeGladeProbes(generator, scene, probes);
}

// Двор анимации: игрок - манекен с аниматором, реквизит на анимациях .yanim,
// ряд манекенов со всеми анимациями модели.
void buildYard(const Generator& generator, Scene& scene, Node3D& area)
{
    const Assets& assets = generator.assets;
    Node& root = area;
    // Ясный ветреный день: краски ярче.
    PostProcessSettings& frameLook = areaLook(area, kSmallArea);
    frameLook.set(&PostProcessEffects::colorGrading, &ColorGrading::enabled, true);
    frameLook.set(&PostProcessEffects::colorGrading, &ColorGrading::saturation, 1.12f);
    areaFloor(area, kSmallArea);
    hint(generator, root, "Yard Hint", {0.0f, 0.0f, 12.0f}, {6.0f, 3.0f, 4.0f}, "showcase.hint.yard");

    // Дверь: петля - узел с проигрывателем, створка сдвинута от петли.
    Node3D& hinge = at(root, "Door Hinge", {-7.0f, 0.0f, 5.0f});
    block(hinge, "Leaf", BlockoutKind::Box, {1.2f, 2.2f, 0.1f}, {0.6f, 0.0f, 0.0f}, builtin::kBlockoutOrangeMaterial);
    auto& knock = hinge.addComponent<AudioSource>();
    knock.setClip(generator.sound("BoxImpact2"));
    auto& door = hinge.addComponent<AnimationPlayer>();
    door.animations = {{assets.doorSwing}};
    door.autoplay = {assets.doorSwing};
    block(
        root,
        "Door Frame",
        BlockoutKind::Box,
        {0.2f, 2.4f, 0.2f},
        {-7.1f, 0.0f, 5.0f},
        builtin::kBlockoutGreyMaterial
    );
    hint(generator, root, "Door Hint", {-7.0f, 0.0f, 6.5f}, {4.0f, 3.0f, 3.0f}, "showcase.hint.yardDoor");

    // Лифт: кинематическое тело, его положение ведёт анимация. Опора блоков
    // снизу: внизу пол лифта вровень с землёй, наверху - с уступом.
    Node3D& shaft = at(root, "Lift Shaft", {7.0f, 0.0f, 5.0f});
    Node3D& lift = block(
        shaft,
        "Lift",
        BlockoutKind::Box,
        {3.0f, 0.3f, 3.0f},
        {0.0f, -0.3f, 0.0f},
        builtin::kBlockoutGreenMaterial
    );
    lift.addComponent<RigidBody>().setMotion(BodyMotion::Kinematic);
    auto& ride = lift.addComponent<AnimationPlayer>();
    ride.animations = {{assets.liftRide}};
    ride.autoplay = {assets.liftRide};
    block(
        root,
        "Lift Ledge",
        BlockoutKind::Box,
        {3.0f, 0.3f, 3.0f},
        {7.0f, 2.7f, 1.5f},
        builtin::kBlockoutGreyMaterial
    );
    hint(generator, root, "Lift Hint", {7.0f, 0.0f, 7.5f}, {4.0f, 3.0f, 2.0f}, "showcase.hint.yardLift");

    // Лампа: яркость света - ступеньками анимации.
    block(
        root,
        "Lamp Post",
        BlockoutKind::Box,
        {0.15f, 2.6f, 0.15f},
        {0.0f, 0.0f, 5.0f},
        builtin::kBlockoutGreyMaterial
    );
    auto& lamp = at<PointLight3D>(root, "Lamp", {0.0f, 2.8f, 5.0f});
    lamp.setIntensity(800.0f);
    lamp.setRange(8.0f);
    lamp.setColor({1.0f, 0.8f, 0.55f});
    // Плафон: тёмное стекло, внутри колба, которая светится, пока лампа горит.
    Node3D& shade = meshNode(lamp, "Shade", builtin::kSphereMesh, assets.lampOffMaterial, Vec3(0.0f));
    shade.transform().setScale(Vec3(0.32f));
    Node3D& bulb = meshNode(lamp, "Bulb", builtin::kSphereMesh, assets.lampGlowMaterial, Vec3(0.0f));
    bulb.transform().setScale(Vec3(0.34f));
    withoutShadows(shade);
    withoutShadows(bulb);
    auto& flicker = lamp.addComponent<AnimationPlayer>();
    flicker.animations = {{assets.lampFlicker}};
    flicker.autoplay = {assets.lampFlicker};
    hint(generator, root, "Lamp Hint", {0.0f, 0.0f, 6.5f}, {3.0f, 3.0f, 3.0f}, "showcase.hint.yardLamp");

    // Ряд манекенов лицом к игроку: по анимации на каждого, последний - ходьба
    // со слоем взмаха на плече.
    const std::vector<std::string> names{"Idle", "Walk", "Run", "Crouch", "CrouchWalk", "Jump", "Wave", "Walk"};
    for (std::size_t i = 0; i < names.size(); ++i) {
        auto* dummy = dynamic_cast<Node3D*>(scene.instantiate(Ref<Prefab>{assets.dummy}, root));
        REQUIRE(dummy);
        dummy->setName("Dummy " + std::to_string(i + 1));
        dummy->transform().setPosition({-10.5f + 3.0f * static_cast<float>(i), 0.0f, -4.0f});
        dummy->transform().setRotation(Quat(glm::radians(Vec3(0.0f, 180.0f, 0.0f))));
        auto& player = *dummy->getComponent<AnimationPlayer>();
        player.autoplay = {assets.dummyAnimations.at(names[i])};
        if (i + 1 == names.size()) {
            Node* shoulder = dummy->find("Dummy/Hips/Spine/Chest/UpperArm.R");
            REQUIRE(shoulder);
            player.layers = {{
                .name = "Wave",
                .mask = {NodeRef{shoulder->id()}},
                .animation = {assets.dummyAnimations.at("Wave")},
            }};
        }
    }
    hint(generator, root, "Row Hint", {0.0f, 0.0f, -1.0f}, {26.0f, 3.0f, 4.0f}, "showcase.hint.yardRow");

    // IK: наблюдатель провожает взглядом голову игрока, другой тянется рукой
    // к плавающему шару.
    Node* eyes = scene.root()->find("Player/Head");
    REQUIRE(eyes);
    auto* watcher = dynamic_cast<Node3D*>(scene.instantiate(Ref<Prefab>{assets.dummy}, root));
    REQUIRE(watcher);
    watcher->setName("Watcher");
    watcher->transform().setPosition({-4.0f, 0.0f, 9.0f});
    watcher->getComponent<AnimationPlayer>()->autoplay = {assets.dummyAnimations.at("Idle")};
    auto& look = watcher->addComponent<LookAtIK>();
    for (const char* bone :
         {"Dummy/Hips/Spine",
          "Dummy/Hips/Spine/Chest",
          "Dummy/Hips/Spine/Chest/Neck",
          "Dummy/Hips/Spine/Chest/Neck/Head"}) {
        Node* found = watcher->find(bone);
        REQUIRE(found);
        look.bones.push_back(NodeRef{found->id()});
    }
    look.target = NodeRef{eyes->id()};
    look.maxAngle = 80.0f;
    hint(generator, root, "Watcher Hint", {-4.0f, 0.0f, 9.0f}, {4.0f, 3.0f, 4.0f}, "showcase.hint.yardWatcher");

    auto* reacher = dynamic_cast<Node3D*>(scene.instantiate(Ref<Prefab>{assets.dummy}, root));
    REQUIRE(reacher);
    reacher->setName("Reacher");
    reacher->transform().setPosition({4.0f, 0.0f, 9.0f});
    reacher->transform().setRotation(Quat(glm::radians(Vec3(0.0f, -90.0f, 0.0f))));
    reacher->getComponent<AnimationPlayer>()->autoplay = {assets.dummyAnimations.at("Idle")};
    Node3D& ball = meshNode(root, "Ball", builtin::kSphereMesh, assets.coinMaterial, {4.9f, 1.3f, 9.0f});
    ball.transform().setScale(Vec3(0.2f));
    auto& drift = ball.addComponent<Oscillator>();
    drift.setPositionAmplitude({0.0f, 0.35f, 0.45f});
    drift.setPeriod(4.0f);
    auto& reach = reacher->addComponent<TwoBoneIK>();
    Node* handBone = reacher->find("Dummy/Hips/Spine/Chest/UpperArm.R/LowerArm.R/Hand.R");
    REQUIRE(handBone);
    reach.end = NodeRef{handBone->id()};
    reach.target = NodeRef{ball.id()};
    Node3D& elbowPole = at(*reacher, "Elbow Pole", {0.6f, 1.0f, 1.0f});
    reach.pole = NodeRef{elbowPole.id()};
    hint(generator, root, "Reacher Hint", {4.0f, 0.0f, 9.0f}, {4.0f, 3.0f, 4.0f}, "showcase.hint.yardReacher");

    // Лестница: ступени по 0.15 м до площадки и спуск с другой стороны, на
    // них ноги ставит FootIK. Поднимается к -Z.
    const auto step = [&](const std::string& name, float height, float z, float depth) {
        block(root, name, BlockoutKind::Box, {2.0f, height, depth}, {-12.0f, 0.0f, z}, builtin::kBlockoutGreyMaterial);
    };
    for (int i = 0; i < kYardStairSteps; ++i) {
        step(
            "Stair " + std::to_string(i + 1),
            kYardStairRise * static_cast<float>(i + 1),
            kYardStairStart - kYardStairTread * static_cast<float>(i),
            kYardStairTread
        );
    }
    const float landing = kYardStairStart - kYardStairTread * (static_cast<float>(kYardStairSteps) - 0.5f);
    step("Stair Landing", kYardStairTop, landing - kYardStairLanding * 0.5f, kYardStairLanding);
    for (int i = 1; i < kYardStairSteps; ++i) {
        step(
            "Stair Down " + std::to_string(i),
            kYardStairTop - kYardStairRise * static_cast<float>(i),
            landing - kYardStairLanding - kYardStairTread * (static_cast<float>(i) - 0.5f),
            kYardStairTread
        );
    }
    hint(generator, root, "Stairs Hint", {-12.0f, 0.0f, 10.5f}, {3.0f, 3.0f, 3.0f}, "showcase.hint.yardStairs");

    // Кабель: цепочка из шести звеньев тянется концом к шару, что ходит по кругу.
    Node3D& anchor = at(root, "Cable", {12.0f, 0.0f, 9.0f});
    block(anchor, "Post", BlockoutKind::Box, {0.3f, 0.6f, 0.3f}, {0.0f, 0.0f, 0.0f}, builtin::kBlockoutGreyMaterial);
    auto& cable = anchor.addComponent<ChainIK>();
    Node3D* link = &at(anchor, "Link 1", {0.0f, 0.6f, 0.0f});
    for (int i = 0; i < 6; ++i) {
        cable.bones.push_back(NodeRef{link->id()});
        block(
            *link,
            "Segment",
            BlockoutKind::Box,
            {0.12f, 0.3f, 0.12f},
            {0.0f, 0.0f, 0.0f},
            builtin::kBlockoutOrangeMaterial
        );
        link = &at(*link, i < 5 ? "Link " + std::to_string(i + 2) : std::string("Tip"), {0.0f, 0.3f, 0.0f});
    }
    // Последняя кость цепочки - её конец: он и тянется к цели.
    cable.bones.push_back(NodeRef{link->id()});
    cable.maxBend = 35.0f;
    Node3D& lure = meshNode(root, "Lure", builtin::kSphereMesh, assets.coinMaterial, {12.0f, 1.9f, 9.0f});
    lure.transform().setScale(Vec3(0.2f));
    auto& orbit = lure.addComponent<Oscillator>();
    orbit.setPositionAmplitude({0.6f, 0.2f, 0.6f});
    orbit.setPeriod(5.0f);
    cable.target = NodeRef{lure.id()};
    hint(generator, root, "Cable Hint", {12.0f, 0.0f, 10.5f}, {3.0f, 3.0f, 3.0f}, "showcase.hint.yardCable");

    // Рэгдоллы: манекен с мышцами стоит под ударами шара и выпрямляется,
    // обмякший падает с ящика.
    const auto ragdolled = [&](const std::string& name, const Vec3& position, RagdollMode mode) -> Node3D& {
        auto* dummy = dynamic_cast<Node3D*>(scene.instantiate(Ref<Prefab>{assets.dummy}, root));
        REQUIRE(dummy);
        dummy->setName(name);
        dummy->transform().setPosition(position);
        dummy->getComponent<AnimationPlayer>()->autoplay = {assets.dummyAnimations.at("Idle")};
        auto& ragdoll = dummy->addComponent<Ragdoll>();
        ragdoll.setParts(ragdollParts(*dummy, scene.services().resources(), kDefaultRagdollMass));
        REQUIRE_FALSE(ragdoll.parts().empty());
        ragdoll.setMode(mode);

        return *dummy;
    };
    Node3D& puppet = ragdolled("Puppet", {8.0f, 0.0f, 13.0f}, RagdollMode::Powered);
    puppet.transform().setRotation(Quat(glm::radians(Vec3(0.0f, -90.0f, 0.0f))));
    // Мышцы мягче, чем по умолчанию: удар видно, и поза всё равно возвращается.
    auto& muscles = *puppet.getComponent<Ragdoll>();
    muscles.setStiffness(250.0f);
    Node3D& swinger = meshNode(root, "Swinger", builtin::kSphereMesh, assets.coinMaterial, {9.6f, 1.35f, 13.0f});
    swinger.transform().setScale(Vec3(0.5f));
    swinger.addComponent<RigidBody>().setMotion(BodyMotion::Kinematic);
    swinger.addComponent<SphereCollider>();
    auto& swing = swinger.addComponent<Oscillator>();
    swing.setPositionAmplitude({1.4f, 0.0f, 0.0f});
    swing.setPeriod(3.0f);
    hint(generator, root, "Puppet Hint", {8.5f, 0.0f, 12.0f}, {4.0f, 3.0f, 3.0f}, "showcase.hint.yardPuppet");

    block(
        root,
        "Ledge Crate",
        BlockoutKind::Box,
        {1.0f, 1.0f, 1.0f},
        {-9.0f, 0.0f, 13.0f},
        builtin::kBlockoutOrangeMaterial
    );
    ragdolled("Sleeper", {-8.75f, 1.0f, 13.0f}, RagdollMode::Limp);
    hint(generator, root, "Sleeper Hint", {-8.5f, 0.0f, 12.0f}, {4.0f, 3.0f, 3.0f}, "showcase.hint.yardSleeper");
}

// Манекен-пешеход: контроллер персонажа, агент навигации со скоростью шага
// манекена, аниматор и патруль по точкам route.
Node3D& addWalker(
    const Generator& generator,
    Scene& scene,
    Node& parent,
    const std::string& name,
    const Vec3& position,
    const std::vector<NodeRef>& route
)
{
    Node3D& walker = placePrefab(scene, parent, generator.assets.dummy, position);
    walker.setName(name);
    walker.addComponent<CharacterController>();
    auto& agent = walker.addComponent<NavigationAgent>();
    agent.speed = kDummyWalkSpeed;
    addDummyAnimator(generator, walker);
    auto& patrol = generator.script(walker, "Patrol", {{"wait", 0.4f}});
    std::vector<PropertyValue> points(route.begin(), route.end());
    REQUIRE(setProperty(patrol, "waypoints", PropertyValue{ListValue{.items = points}}, generator.registry));

    return walker;
}

// Комната навигации: персонажи ходят по запечённой карте - расходятся в
// коридоре, лезут по лестнице на уступ и спрыгивают, обходят болото; ящик
// (подвижное препятствие) можно перенести им на дорогу; в углу - ходьба по
// щелчку с видом сверху. Гизмо навигации включены.
void buildPaths(const Generator& generator, Scene& scene, Node3D& area, const PlayerRigs& rigs)
{
    const Assets& assets = generator.assets;
    Node& root = area;
    // Свечение шире обычного: зоны ходьбы по щелчку светятся мягче.
    PostProcessSettings& frameLook = areaLook(area, kSmallArea);
    frameLook.set(&PostProcessEffects::bloom, &Bloom::intensity, 0.07f);
    auto& region = root.addChild<NavigationRegion3D>("Navigation");
    block(
        region,
        "Ground",
        BlockoutKind::Box,
        {40.0f, 1.0f, 40.0f},
        {0.0f, -1.0f, 0.0f},
        builtin::kBlockoutFloorMaterial
    );
    hint(generator, root, "Paths Hint", {0.0f, 0.0f, 14.0f}, {6.0f, 3.0f, 4.0f}, "showcase.hint.paths");
    generator.script(at(root, "Gizmos", Vec3(0.0f)), "NavigationGizmos");
    Node3D& routes = at(root, "Routes", Vec3(0.0f));
    const auto point = [&](const std::string& name, const Vec3& position) {
        return NodeRef{at(routes, name, position).id()};
    };

    // Коридор в 3 м: две тройки идут навстречу и расходятся.
    block(
        region,
        "North Wall",
        BlockoutKind::Box,
        {20.0f, 1.2f, 0.4f},
        {0.0f, 0.0f, 2.5f},
        builtin::kBlockoutGreyMaterial
    );
    block(
        region,
        "South Wall",
        BlockoutKind::Box,
        {20.0f, 1.2f, 0.4f},
        {0.0f, 0.0f, 5.5f},
        builtin::kBlockoutGreyMaterial
    );
    const NodeRef west = point("Corridor West", {-13.0f, 0.0f, 4.0f});
    const NodeRef east = point("Corridor East", {13.0f, 0.0f, 4.0f});
    for (int i = 0; i < 3; ++i) {
        const float offset = static_cast<float>(i) * 1.2f;
        addWalker(
            generator,
            scene,
            root,
            "Eastbound " + std::to_string(i + 1),
            {-12.0f - offset, 0.0f, 3.6f + 0.4f * static_cast<float>(i)},
            {east, west}
        );
        addWalker(
            generator,
            scene,
            root,
            "Westbound " + std::to_string(i + 1),
            {12.0f + offset, 0.0f, 4.4f - 0.4f * static_cast<float>(i)},
            {west, east}
        );
    }
    hint(generator, root, "Corridor Hint", {0.0f, 0.0f, 7.5f}, {6.0f, 3.0f, 3.0f}, "showcase.hint.pathsCorridor");

    // Уступ: на него ведёт лестница (подъём), с другой стороны - прыжок вниз.
    constexpr float kLedge = 1.2f;
    block(
        region,
        "Ledge",
        BlockoutKind::Box,
        {6.0f, kLedge, 4.0f},
        {-12.0f, 0.0f, -9.0f},
        builtin::kBlockoutGreyMaterial
    );
    for (const float side : {-0.4f, 0.4f}) {
        meshNode(
            root,
            "Ladder Rail",
            builtin::kCubeMesh,
            builtin::kBlockoutOrangeMaterial,
            {-12.0f + side, kLedge * 0.5f, -6.95f}
        )
            .transform()
            .setScale({0.06f, kLedge, 0.06f});
    }
    auto& ladder = region.addChild<NavigationLink3D>("Ladder");
    ladder.transform().setPosition({-12.0f, 0.0f, -6.2f});
    ladder.end = {0.0f, kLedge, -1.6f};
    ladder.kind = NavigationLinkKind::Climb;
    ladder.speed = 1.0f;
    auto& drop = region.addChild<NavigationLink3D>("Jump Down");
    drop.transform().setPosition({-9.4f, kLedge, -9.0f});
    drop.end = {1.8f, -kLedge, 0.0f};
    drop.bidirectional = false;
    drop.jumpHeight = 0.4f;
    addWalker(
        generator,
        scene,
        root,
        "Climber",
        {-14.0f, 0.0f, -4.0f},
        {point("Ladder Foot", {-13.0f, 0.0f, -4.5f}),
         point("Ledge Top", {-13.5f, kLedge, -10.0f}),
         point("Below Ledge", {-6.5f, 0.0f, -9.0f})}
    );
    hint(generator, root, "Ledge Hint", {-12.0f, 0.0f, -4.5f}, {5.0f, 3.0f, 3.0f}, "showcase.hint.pathsLedge");

    // Болото: проходимо, но дорого - путь идёт в обход его концов.
    Node3D& swamp = block(
        region,
        "Swamp",
        BlockoutKind::Box,
        {4.0f, 0.05f, 8.0f},
        {6.0f, 0.0f, -8.0f},
        assets.swampMaterial
    );
    swamp.addComponent<NavigationSurface>().area = kSwampArea;
    addWalker(
        generator,
        scene,
        root,
        "Swamp Walker",
        {2.0f, 0.0f, -8.0f},
        {point("Swamp East", {10.5f, 0.0f, -8.0f}), point("Swamp West", {1.5f, 0.0f, -8.0f})}
    );
    hint(generator, root, "Swamp Hint", {6.0f, 0.0f, -3.0f}, {5.0f, 3.0f, 3.0f}, "showcase.hint.pathsSwamp");

    // Ящик - подвижное препятствие: поднимите (E) и поставьте в коридор.
    Node3D& crate = placePrefab(scene, root, assets.crate, {-2.0f, 0.5f, 7.5f});
    crate.addComponent<NavigationObstacle>();
    hint(generator, root, "Crate Hint", {-2.0f, 0.0f, 8.5f}, {3.0f, 3.0f, 3.0f}, "showcase.hint.pathsCrate");

    // Угол ходьбы по щелчку: вид сверху, курсор, метка цели.
    Node3D& player = *static_cast<Node3D*>(scene.root()->find("Player"));
    // Агент игрока - только в углу щелчков: толпа навигации расталкивает
    // агентов, и боец ринга или стражник не подошли бы к игроку вплотную.
    auto& clickAgent = player.addComponent<NavigationAgent>();
    clickAgent.speed = kDummyWalkSpeed;
    clickAgent.setEnabled(false);
    Node3D& marker = meshNode(root, "Click Marker", builtin::kCylinderMesh, assets.coinMaterial, Vec3(0.0f));
    marker.transform().setScale({0.5f, 0.02f, 0.5f});
    marker.setActive(false);
    player.getComponent<PlayerController>()->setClickMarker(NodeRef{marker.id()});
    Node3D& clicks = at(root, "Click Corner", {12.0f, 0.0f, 12.0f});
    // Площадка на полу показывает, где ходят по щелчку; без коллайдера -
    // её не видят ни физика, ни карта.
    Node3D& pad = meshNode(clicks, "Pad", builtin::kCubeMesh, assets.zoneMaterial, {0.0f, 0.01f, 0.0f});
    pad.transform().setScale({8.0f, 0.02f, 8.0f});
    withoutShadows(pad);
    Node3D& zone = cameraZone(generator, clicks, "Click Zone", {8.0f, 3.0f, 8.0f}, rigs, *rigs.top);
    generator.script(zone, "ClickZone");
    abilityZone(generator, clicks, "Click Agent Zone", {8.0f, 3.0f, 8.0f}, "NavigationAgent");
    hint(generator, clicks, "Click Hint", Vec3(0.0f), {8.0f, 3.0f, 8.0f}, "showcase.hint.pathsClick");

    addPortal(generator, root, {-16.0f, 0.0f, 14.0f}, assets.strategy, "showcase.hint.strategyPortal");
    bakeInto(generator, scene, region, kPathsMap);
}

// Стратегия: вид сверху, курсор, рамкой выделяются юниты, правая кнопка
// отправляет их строем - через лабиринт, по лестнице на башню и прыжком на
// низкие площадки. Назад - кнопкой.
void buildStrategy(const Generator& generator, Scene& scene)
{
    const Assets& assets = generator.assets;
    editor::buildNewScene(scene, "Strategy");
    Node& root = *scene.root();
    sceneLook(generator, scene);
    Camera3D& camera = cameraOf(scene);
    camera.transform().setPosition({0.0f, 24.0f, 18.0f});
    camera.transform().setRotation(Quat(glm::radians(Vec3(-55.0f, 0.0f, 0.0f))));
    // Вид сверху с контуром: юниты и стены читаются как на карте.
    camera.postProcess().set(&PostProcessEffects::outline, &Outline::enabled, true);
    camera.postProcess().set(&PostProcessEffects::colorGrading, &ColorGrading::enabled, true);
    camera.postProcess().set(&PostProcessEffects::colorGrading, &ColorGrading::saturation, 1.15f);
    auto& region = root.addChild<NavigationRegion3D>("Navigation");
    block(
        region,
        "Ground",
        BlockoutKind::Box,
        {40.0f, 1.0f, 40.0f},
        {0.0f, -1.0f, 0.0f},
        builtin::kBlockoutFloorMaterial
    );
    generator.script(at(root, "Gizmos", Vec3(0.0f)), "NavigationGizmos");

    // Лабиринт: стены с проходами.
    for (const auto& [name, size, position] : std::vector<std::tuple<const char*, Vec3, Vec3>>{
             {"Maze North", {14.0f, 1.2f, 0.4f}, {-3.0f, 0.0f, -2.0f}},
             {"Maze South", {14.0f, 1.2f, 0.4f}, {3.0f, 0.0f, 3.0f}},
             {"Maze West", {0.4f, 1.2f, 8.0f}, {-10.0f, 0.0f, 3.0f}},
             {"Maze East", {0.4f, 1.2f, 8.0f}, {10.0f, 0.0f, -2.0f}},
             {"Maze Middle", {0.4f, 1.2f, 4.0f}, {0.0f, 0.0f, 0.5f}},
         }) {
        block(region, name, BlockoutKind::Box, size, position, builtin::kBlockoutGreyMaterial);
    }
    // Башня с лестницей и две низкие площадки, на которые запрыгивают.
    constexpr float kTower = 1.6f;
    block(
        region,
        "Tower",
        BlockoutKind::Box,
        {4.0f, kTower, 4.0f},
        {-12.0f, 0.0f, -11.0f},
        builtin::kBlockoutGreyMaterial
    );
    auto& ladder = region.addChild<NavigationLink3D>("Ladder");
    ladder.transform().setPosition({-12.0f, 0.0f, -8.2f});
    ladder.end = {0.0f, kTower, -1.6f};
    ladder.kind = NavigationLinkKind::Climb;
    ladder.speed = 1.0f;
    constexpr float kPlatform = 0.6f;
    for (const auto& [name, x] :
         std::vector<std::pair<const char*, float>>{{"Platform West", 4.0f}, {"Platform East", 12.0f}}) {
        block(
            region,
            name,
            BlockoutKind::Box,
            {3.0f, kPlatform, 3.0f},
            {x, 0.0f, -11.0f},
            builtin::kBlockoutOrangeMaterial
        );
        auto& jump = region.addChild<NavigationLink3D>(std::string(name) + " Jump");
        jump.transform().setPosition({x, 0.0f, -8.6f});
        jump.end = {0.0f, kPlatform, -1.4f};
        jump.jumpHeight = 0.5f;
    }

    // Юниты: манекены с кольцом выделения.
    for (int i = 0; i < kStrategyUnits; ++i) {
        const Vec3 position(-6.0f + static_cast<float>(i % 4) * 1.3f, 0.0f, 10.0f + static_cast<float>(i / 4) * 1.3f);
        Node3D& unit = placePrefab(scene, root, assets.dummy, position);
        unit.setName("Unit " + std::to_string(i + 1));
        unit.setGroups({"unit"});
        unit.addComponent<CharacterController>();
        unit.addComponent<NavigationAgent>().speed = kDummyRunSpeed;
        addDummyAnimator(generator, unit);
        Node3D&
            ring = meshNode(unit, "Selection Ring", builtin::kCylinderMesh, assets.coinMaterial, {0.0f, 0.02f, 0.0f});
        ring.transform().setScale({0.9f, 0.02f, 0.9f});
        withoutShadows(ring);
        ring.setActive(false);
    }

    // Интерфейс: курсор виден, рамка выделения, подсказка и кнопка назад.
    auto& controls = at(root, "Commander", Vec3(0.0f));
    controls.addComponent<InputContext>().setCursor(CursorMode::Visible);
    auto& canvas = root.addChild<UiCanvas>("Canvas");
    canvas.setScaleMode(CanvasScale::ConstantPixelSize);
    // Рамка выделения: зелёная обводка в два пикселя, внутри - едва заметная
    // заливка; щелчки идут сквозь неё.
    constexpr Vec4 kFrameColor{0.3f, 1.0f, 0.4f, 1.0f};
    constexpr float kFrameLine = 2.0f;
    auto& frame = canvas.addChild<Panel>("Selection Frame");
    frame.setTexture({});
    frame.setColor({kFrameColor.r, kFrameColor.g, kFrameColor.b, 0.12f});
    frame.setPointerFilter(PointerFilter::Ignore);
    for (const auto& [name, low, high, from, to] : std::vector<std::tuple<const char*, Vec2, Vec2, Vec2, Vec2>>{
             {"Top", {0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, kFrameLine}},
             {"Bottom", {0.0f, 1.0f}, {1.0f, 1.0f}, {0.0f, -kFrameLine}, {0.0f, 0.0f}},
             {"Left", {0.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, 0.0f}, {kFrameLine, 0.0f}},
             {"Right", {1.0f, 0.0f}, {1.0f, 1.0f}, {-kFrameLine, 0.0f}, {0.0f, 0.0f}},
         }) {
        auto& edge = frame.addChild<Panel>(name);
        place(edge, low, high, from, to);
        edge.setTexture({});
        edge.setColor(kFrameColor);
        edge.setPointerFilter(PointerFilter::Ignore);
    }
    frame.setActive(false);
    auto& back = canvas.addChild<Button>("Back");
    back.setText("showcase.back");
    back.setTranslate(true);
    back.rectTransform().setOffsetMin({16.0f, 16.0f});
    back.rectTransform().setOffsetMax({176.0f, 60.0f});
    auto& actions = back.addComponent<MenuActions>();
    actions.targetScene = {assets.world};
    actions.inBackground = true;
    // Назад - к порталу стратегии в квартале путей, а не в начало мира.
    auto& note = generator.script(back, "TravelNote", {{"arrival", std::string(kFromStrategy)}});
    connect(back, "onPressed", note, "note", generator.registry);
    connect(back, "onPressed", actions, "loadScene", generator.registry);
    auto& help = label(canvas, "Help", "showcase.hint.strategy", 20.0f);
    help.setTranslate(true);
    help.rectTransform().setOffsetMin({200.0f, 24.0f});
    help.rectTransform().setOffsetMax({1200.0f, 60.0f});
    generator.script(controls, "Commander", {{"camera", NodeRef{camera.id()}}, {"frame", NodeRef{frame.id()}}});

    bakeInto(generator, scene, region, kStrategyMap);
}

// Тир: игрок стреляет (Fire) от первого лица, следы пуль из пула декалей
// остаются на мишенях и стенах и едут вместе с ящиками на полке;
// краскомёт кидает шарики краски, и их брызги остаются на стене (декали
// ударов частиц); лужа на полу темнее и блестит, кольца мишеней -
// декали-узлы своего шейдера.
void buildRange(const Generator& generator, Scene& scene, Node3D& area, const PlayerRigs& rigs)
{
    const Assets& assets = generator.assets;
    Node& root = area;
    const ResourceId wall = builtin::kBlockoutWallMaterial;
    areaFloor(area, kSmallArea);
    block(root, "Back Wall", BlockoutKind::Box, {24.0f, 5.0f, 0.4f}, {0.0f, 0.0f, -14.0f}, wall);
    block(root, "Paint Wall", BlockoutKind::Box, {0.4f, 4.0f, 14.0f}, {11.0f, 0.0f, -5.0f}, wall);
    auto* player = dynamic_cast<Node3D*>(scene.root()->find("Player"));
    REQUIRE(player);
    // Весь тир - от первого лица: точка прицела HUD - куда летит выстрел;
    // автомат - только здесь.
    constexpr Vec3 kRangeZone{24.0f, 6.0f, 30.0f};
    cameraZone(generator, root, "Range First Person", kRangeZone, rigs, *rigs.first);
    abilityZone(generator, area, "Gun Zone", kRangeZone, "PlayerGun");
    const Node& sparks = *addEmitter(root, "Shot Sparks", assets.punchImpact, Vec3(0.0f, -5.0f, 0.0f)).owner();
    generator
        .script(
            *player,
            "PlayerGun",
            {{"hole", ResourceRef{assets.bulletHoleMaterial}}, {"sparks", NodeRef{sparks.id()}}}
        )
        .setEnabled(false);
    hint(generator, root, "Range Hint", {0.0f, 0.0f, 8.0f}, {6.0f, 3.0f, 4.0f}, "showcase.hint.range");

    // Мишени: щиты на стойках, кольца - декаль-узел шейдера TargetRings.
    for (int i = 0; i < 3; ++i) {
        const float x = -5.0f + static_cast<float>(i) * 5.0f;
        Node3D& stand = at(root, "Target " + std::to_string(i + 1), {x, 0.0f, -9.0f});
        block(stand, "Post", BlockoutKind::Box, {0.15f, 1.2f, 0.15f}, Vec3(0.0f), builtin::kBlockoutDarkMaterial);
        block(
            stand,
            "Board",
            BlockoutKind::Box,
            {1.8f, 1.8f, 0.1f},
            {0.0f, 1.2f, 0.0f},
            builtin::kBlockoutGreyMaterial
        );
        auto& rings = at(stand, "Rings", {0.0f, 2.1f, 0.05f}).addComponent<Decal>();
        rings.size = {1.6f, 1.6f, 0.2f};
        rings.material = {assets.targetMaterial};
    }

    // Ящики на полке: попадание толкает ящик, след едет вместе с ним.
    Node3D& shelf = at(root, "Shelf", {-8.0f, 0.0f, -3.0f});
    block(shelf, "Plank", BlockoutKind::Box, {3.6f, 0.2f, 1.2f}, {0.0f, 1.0f, 0.0f}, builtin::kBlockoutDarkMaterial);
    for (int i = 0; i < 3; ++i) {
        auto* crate = dynamic_cast<Node3D*>(scene.instantiate(Ref<Prefab>{assets.crate}, shelf));
        REQUIRE(crate);
        crate->setName("Crate " + std::to_string(i + 1));
        crate->transform().setPosition({-1.2f + static_cast<float>(i) * 1.2f, 1.7f, 0.0f});
    }
    hint(generator, root, "Crates Hint", {-8.0f, 0.0f, 0.0f}, {5.0f, 3.0f, 3.0f}, "showcase.hint.rangeCrates");

    // Краскомёт: шарики летят к стене справа, брызги остаются на ней.
    Node3D& cannon = at(root, "Paint Cannon", {3.0f, 0.0f, -3.0f});
    block(cannon, "Barrel", BlockoutKind::Cylinder, {0.4f, 1.2f, 0.4f}, Vec3(0.0f), builtin::kBlockoutBlueMaterial);
    // Ось фигуры частиц - +Y: повёрнутая к стене (+X) и чуть вверх; над
    // стволом, чтобы шарики не бились о его коллайдер.
    auto& balls = addEmitter(cannon, "Balls", assets.paintBalls, {0.0f, 1.5f, 0.0f});
    static_cast<Node3D*>(balls.owner())->transform().setRotation(Quat(glm::radians(Vec3(0.0f, 0.0f, -70.0f))));
    hint(generator, root, "Paint Hint", {5.0f, 0.0f, -3.0f}, {4.0f, 3.0f, 4.0f}, "showcase.hint.rangePaint");

    // Лужа: декаль на полу, проецирует вниз: темнее и глаже, без своих неровностей.
    Node3D& puddleNode = at(root, "Puddle", {5.0f, 0.1f, 4.0f});
    puddleNode.transform().setRotation(Quat(glm::radians(Vec3(-90.0f, 0.0f, 0.0f))));
    auto& puddle = puddleNode.addComponent<Decal>();
    puddle.size = {5.0f, 5.0f, 0.4f};
    puddle.material = {assets.puddleMaterial};
    hint(generator, root, "Puddle Hint", {5.0f, 0.0f, 4.0f}, {5.0f, 3.0f, 5.0f}, "showcase.hint.rangePuddle");
}

// Рельсы: поезд едет по замкнутому сплайну и стоит на станции, полотно под
// ним - куб, уложенный вдоль кривой (SplineMesh); вдоль дорожки - забор из
// столбов (SplineScatter), и камера едет по рельсу рядом с игроком
// (FollowCamera с track); по проводу между опорами бегут искры (фигура
// частиц Spline).
void buildRails(const Generator& generator, Scene& scene, Node3D& area, const PlayerRigs& rigs)
{
    const Assets& assets = generator.assets;
    Node& root = area;
    areaFloor(area, kSmallArea);
    auto* player = dynamic_cast<Node3D*>(scene.root()->find("Player"));
    REQUIRE(player);
    // У дальнего угла квартала мимо проходит кольцо поезда (buildRailway).
    hint(generator, root, "Rails Hint", {-15.0f, 0.0f, -15.0f}, {8.0f, 3.0f, 8.0f}, "showcase.hint.rails");

    // Забор вдоль дорожки слева и камера на рельсе рядом.
    Node3D& fence = at(root, "Fence", {-16.0f, 0.0f, 12.0f});
    auto& fenceLine = fence.addComponent<Spline>();
    fenceLine.setPoints({
        {.position = {0.0f, 0.0f, 0.0f}},
        {.position = {1.0f, 0.0f, -12.0f}},
        {.position = {-1.0f, 0.0f, -26.0f}},
    });
    auto& posts = fence.addComponent<SplineScatter>();
    posts.setSpacing(1.5f);
    posts.setRandomOffset({0.05f, 0.0f, 0.1f});
    posts.setRandomYawDegrees(8.0f);
    posts.setSeed(7);
    posts.setPrefab({assets.post});
    Node3D& track = at(root, "Dolly Track", {-19.0f, 3.0f, 12.0f});
    auto& trackLine = track.addComponent<Spline>();
    trackLine.setPoints({
        {.position = {0.0f, 0.0f, 0.0f}, .tangent = SplineTangent::Linear},
        {.position = {0.0f, 0.0f, -26.0f}, .tangent = SplineTangent::Linear},
    });
    Node3D& dolly = at(root, "Dolly Rig", {-19.0f, 3.0f, 12.0f});
    auto& camera = dolly.addComponent<FollowCamera>();
    camera.setTarget({player->id()});
    camera.setOffset({-5.0f, 2.0f, 0.0f});
    camera.setOffsetSpace(FollowSpace::World);
    camera.setTrack({track.id(), trackLine.id()});
    camera.setPriority(0);
    Node3D& walk = at(root, "Dolly Walk", {-14.0f, 0.0f, -1.0f});
    cameraZone(generator, walk, "Dolly Zone", {4.0f, 4.0f, 26.0f}, rigs, dolly);
    hint(generator, walk, "Dolly Hint", Vec3(0.0f), {4.0f, 3.0f, 26.0f}, "showcase.hint.railsDolly");
    hint(generator, root, "Fence Hint", {-12.0f, 0.0f, 12.0f}, {4.0f, 3.0f, 3.0f}, "showcase.hint.railsFence");

    // Провод между опорами справа: искры по всей длине.
    for (const float z : {2.0f, -10.0f}) {
        block(
            root,
            "Pole " + std::to_string(static_cast<int>(-z)),
            BlockoutKind::Cylinder,
            {0.3f, 3.5f, 0.3f},
            {16.0f, 0.0f, z},
            builtin::kBlockoutDarkMaterial
        );
    }
    Node3D& wire = at(root, "Wire", {16.0f, 3.4f, 2.0f});
    wire.addComponent<MeshRenderer>().setMaterials({{builtin::kBlockoutDarkMaterial}});
    auto& wireLine = wire.addComponent<Spline>();
    wireLine.setPoints({
        {.position = {0.0f, 0.0f, 0.0f}},
        {.position = {0.0f, -0.8f, -6.0f}},
        {.position = {0.0f, 0.0f, -12.0f}},
    });
    auto& cable = wire.addComponent<SplineMesh>();
    cable.setScale({0.05f, 0.05f, 0.5f});
    cable.setSourceMesh({builtin::kCubeMesh});
    wire.addComponent<ParticleEmitter>().setEffect({assets.wireSparks});
    hint(generator, root, "Wire Hint", {13.0f, 0.0f, -4.0f}, {4.0f, 3.0f, 6.0f}, "showcase.hint.railsWire");
}

// Кольцо поезда вокруг всех кварталов: четыре станции посередине сторон
// мира, между ними длинные касательные скругляют углы мимо углов кварталов
// (в паре метров от их ровной земли). Под кольцом земля ровная.
constexpr float kRailEast = 100.0f;
constexpr float kRailNorth = 100.0f;
constexpr float kRailSouth = 118.0f;
constexpr float kRailCornerTangent = 280.0f;
constexpr float kRailHalfWidth = 3.0f;
constexpr const char* kRailLoop = "Railway/Rail Loop";

std::vector<SplinePoint> railRing()
{
    const auto station = [](const Vec3& position, const Vec3& along) {
        return SplinePoint{
            .position = position,
            .tangent = SplineTangent::Free,
            .inTangent = along * kRailCornerTangent,
            .outTangent = along * kRailCornerTangent,
        };
    };

    return {
        station({-kRailEast, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}),
        station({0.0f, 0.0f, -kRailNorth}, {1.0f, 0.0f, 0.0f}),
        station({kRailEast, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}),
        station({0.0f, 0.0f, kRailSouth}, {-1.0f, 0.0f, 0.0f}),
    };
}

// Поезд по кольцу railRing: полотно - куб 3 x 0.1 x 2 м кусками вдоль
// кривой, на каждой станции стоянка.
void buildRailway(Scene& scene)
{
    Node3D& railway = at(*scene.root(), "Railway", Vec3(0.0f));
    Node3D& loop = at(railway, "Rail Loop", {0.0f, 0.05f, 0.0f});
    loop.addComponent<MeshRenderer>().setMaterials({{builtin::kBlockoutDarkMaterial}});
    auto& rails = loop.addComponent<Spline>();
    rails.setClosed(true);
    rails.setPoints(railRing());
    auto& bed = loop.addComponent<SplineMesh>();
    bed.setScale({3.0f, 0.1f, 2.0f});
    bed.setSourceMesh({builtin::kCubeMesh});
    Node3D& train = at(railway, "Train", Vec3(0.0f));
    Node3D& body = at(train, "Body", {0.0f, 1.1f, 0.0f});
    body.transform().setScale({2.4f, 2.0f, 6.0f});
    body.addComponent<MeshRenderer>().setMesh({builtin::kCubeMesh});
    body.getComponent<MeshRenderer>()->setMaterials({{builtin::kBlockoutOrangeMaterial}});
    auto& path = train.addComponent<PathMover>();
    path.setSpline({loop.id(), rails.id()});
    path.setMode(PathMode::Loop);
    path.setSpeed(12.0f);
    path.setWait(3.0f);
    path.setRotate(true);
    path.setEasing(Easing::Linear);
}

// Кольцо поезда в плоскости земли ломаной через шаг kRailLineStep метров:
// под ним ландшафт ровный (distanceToFlat). Где все точки ломаной, знает
// и её рамка rim - расстояния по большей оси от середины мира.
constexpr float kRailLineStep = 8.0f;

struct RailLine {
    std::vector<Vec2> points;
    float nearRim = 0.0f;
    float farRim = 0.0f;
};

RailLine railLine(Scene& scene)
{
    const Node* rails = scene.root()->find(kRailLoop);
    REQUIRE(rails);
    const Spline* spline = rails->getComponent<Spline>();
    REQUIRE(spline);
    RailLine line;
    line.nearRim = std::numeric_limits<float>::max();
    const int steps = static_cast<int>(std::ceil(spline->length() / kRailLineStep));
    for (int i = 0; i <= steps; ++i) {
        const Vec3 at = spline->pointAt(spline->length() * static_cast<float>(i) / static_cast<float>(steps));
        line.points.emplace_back(at.x, at.z);
        const float rim = std::max(std::abs(at.x), std::abs(at.z));
        line.nearRim = std::min(line.nearRim, rim);
        line.farRim = std::max(line.farRim, rim);
    }

    return line;
}

// Ландшафт мира: квадрат kTerrainSide с серединой в начале координат.
// Под площадками кварталов и вдоль дорог к ним из деревни земля ровная, на
// kGroundBelowFloors ниже полов; между ними холмы, к краю горы со снегом,
// закрывающие горизонт.
constexpr float kTerrainSide = 448.0f;
constexpr int kTerrainResolution = 1024;
constexpr int kTerrainWeightResolution = 512;
constexpr float kTerrainMinHeight = -10.0f;
constexpr float kTerrainMaxHeight = 70.0f;
constexpr const char* kTerrainFile = "scenes/World Terrain.yterrain";
// Ровно на столько метров шире площадок; дорога - полоса такой полуширины.
constexpr float kFlatMargin = 3.0f;
constexpr float kRoadHalfWidth = 3.0f;
// За столько метров от ровного земля поднимается до холмов, а горы - до
// своей высоты: склоны долины "Транспорта" пологие, а не стена.
constexpr float kHillRise = 12.0f;
constexpr float kMountainRise = 50.0f;
// Горы: от этого расстояния до края по большей оси, метры.
constexpr float kMountainsFrom = 140.0f;
constexpr float kMountainsFull = 205.0f;
// Слои ландшафта по порядку весов.
constexpr int kGrassLayer = 0;
constexpr int kRockLayer = 1;
constexpr int kDirtLayer = 2;
constexpr int kSnowLayer = 3;
// Камень - на склонах круче этого, снег - выше этого (в горах и на вершине
// холмов), с плавной границей.
constexpr float kRockSlopeFrom = 30.0f;
constexpr float kRockSlopeFull = 38.0f;
constexpr float kMountainSnow = 30.0f;
constexpr float kPeakSnow = 9.0f;
constexpr float kSnowFade = 3.0f;

// Мелочь ландшафта: трава и цветы, по карте плотности с шагом весов.
constexpr std::size_t kGrassDetail = 0;
constexpr std::size_t kFlowersDetail = 1;
constexpr const char* kFoliageFile = "scenes/World Foliage.yfoliage";
// Виды растительности мира по порядку в файле.
constexpr std::uint32_t kPineKind = 0;
constexpr std::uint32_t kOakKind = 1;
constexpr std::uint32_t kBushKind = 2;
// Деревья - по сетке с таким шагом, метры, со сдвигом в пределах клетки;
// кусты - по своей, мельче.
constexpr float kTreeStep = 6.0f;
constexpr float kBushStep = 5.0f;
// Не ближе стольких метров к ровному (площадки, дороги, рельсы) и к краю
// ландшафта; не круче kTreeSlope и не выше снега.
constexpr float kTreeClearance = 5.0f;
constexpr float kTreeSlope = 32.0f;
// Рощи: где шум рощ выше порога, там лес; ближе к горам он редеет.
constexpr float kGroveThreshold = 0.4f;
// Сторона кадра импостеров растительности, пиксели.
constexpr int kShowcaseImpostorFrame = 64;

// Квартал "Холмы": что лепит ландшафт, места относительно его середины.
constexpr Vec3 kTerracedHill{-16.0f, 0.0f, -12.0f};
constexpr Vec3 kErodedPeak{16.0f, 0.0f, -12.0f};
constexpr Vec3 kCliff{-16.0f, 0.0f, 14.0f};
constexpr Vec3 kCaveHill{16.0f, 0.0f, 16.0f};
// Тоннель пещеры: от устья вдоль +Z, ширина и высота внутри, длина.
constexpr Vec3 kCaveMouth{16.0f, 0.0f, 7.0f};
constexpr float kCaveWidth = 3.0f;
constexpr float kCaveHeight = 2.6f;
constexpr float kCaveLength = 12.0f;

float smoothstep01(float from, float to, float value)
{
    const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);

    return t * t * (3.0f - 2.0f * t);
}

// Шум значений 0..1 на клетках по метру, одна картина на зерно seed.
float latticeValue(int x, int z, std::uint32_t seed)
{
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(z) * 668265263u
                      + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;

    return static_cast<float>(h) / static_cast<float>(std::numeric_limits<std::uint32_t>::max());
}

float valueNoise(float x, float z, std::uint32_t seed)
{
    const float fx = std::floor(x);
    const float fz = std::floor(z);
    const int ix = static_cast<int>(fx);
    const int iz = static_cast<int>(fz);
    const float sx = smoothstep01(0.0f, 1.0f, x - fx);
    const float sz = smoothstep01(0.0f, 1.0f, z - fz);
    const float top = glm::mix(latticeValue(ix, iz, seed), latticeValue(ix + 1, iz, seed), sx);
    const float bottom = glm::mix(latticeValue(ix, iz + 1, seed), latticeValue(ix + 1, iz + 1, seed), sx);

    return glm::mix(top, bottom, sz);
}

// Сумма октав шума 0..1 с первой волной wavelength метров.
float fbm(float x, float z, float wavelength, int octaves, std::uint32_t seed)
{
    float value = 0.0f;
    float amplitude = 1.0f;
    float total = 0.0f;
    float frequency = 1.0f / wavelength;
    for (int octave = 0; octave < octaves; ++octave) {
        value += valueNoise(x * frequency, z * frequency, seed + static_cast<std::uint32_t>(octave)) * amplitude;
        total += amplitude;
        amplitude *= 0.5f;
        frequency *= 2.0f;
    }

    return value / total;
}

float distanceToSegment(const Vec2& point, const Vec2& from, const Vec2& to)
{
    const Vec2 along = to - from;
    const float length = glm::dot(along, along);
    const float t = length > 0.0f ? std::clamp(glm::dot(point - from, along) / length, 0.0f, 1.0f) : 0.0f;

    return glm::length(point - (from + along * t));
}

// Расстояние от точки до ломаной кольца поезда, но не дальше beyond: рамка
// rim отсекает далёкие точки без перебора отрезков (большая ось
// сдвигается не больше, чем сама точка).
float distanceToRail(const Vec2& point, const RailLine& rail, float beyond)
{
    const float rim = std::max(std::abs(point.x), std::abs(point.y));
    if (rim < rail.nearRim - beyond || rim > rail.farRim + beyond) {
        return beyond;
    }
    float nearest = beyond;
    for (std::size_t i = 1; i < rail.points.size(); ++i) {
        nearest = std::min(nearest, distanceToSegment(point, rail.points[i - 1], rail.points[i]));
    }

    return nearest;
}

// Расстояние до ровной земли: площадок кварталов с запасом, дорог из
// деревни к их серединам и полосы под кольцом поезда; 0 - на ровном.
float distanceToFlat(const Vec2& point, const RailLine& rail)
{
    float nearest = std::max(distanceToRail(point, rail, kMountainRise + kRailHalfWidth) - kRailHalfWidth, 0.0f);
    for (const WorldArea& area : kWorldAreas) {
        const Vec2 centre(area.at.x, area.at.z);
        const Vec2 outside = glm::max(
            glm::abs(point - centre) - Vec2(area.size.x, area.size.z) * 0.5f - Vec2(kFlatMargin),
            Vec2(0.0f)
        );
        nearest = std::min(nearest, glm::length(outside));
        nearest = std::min(
            nearest,
            std::max(distanceToSegment(point, Vec2(kVillageAt.x, kVillageAt.z), centre) - kRoadHalfWidth, 0.0f)
        );
    }

    return nearest;
}

// Грунт ли под точкой (дороги и полоса под рельсами): 1 - посередине, к
// краю плавно до 0.
float roadAt(const Vec2& point, const RailLine& rail)
{
    const auto band = [](float distance, float halfWidth) {
        return 1.0f - smoothstep01(halfWidth - 1.0f, halfWidth + 0.5f, distance);
    };
    float road = band(distanceToRail(point, rail, kRailHalfWidth + 1.0f), kRailHalfWidth);
    for (const WorldArea& area : kWorldAreas) {
        const float distance = distanceToSegment(point, Vec2(kVillageAt.x, kVillageAt.z), Vec2(area.at.x, area.at.z));
        road = std::max(road, band(distance, kRoadHalfWidth));
    }

    return road;
}

float gaussian(const Vec2& offset, const Vec2& sigma)
{
    const Vec2 scaled = offset / sigma;

    return std::exp(-0.5f * glm::dot(scaled, scaled));
}

// Высота мира без того, что лепит квартал "Холмы": ровное, холмы и горы.
float worldGroundHeight(const Vec2& point, const RailLine& rail)
{
    const float rim = std::max(std::abs(point.x), std::abs(point.y));
    const float hills = 1.0f + 8.0f * fbm(point.x, point.y, 70.0f, 4, 101);
    const float mountains = smoothstep01(kMountainsFrom, kMountainsFull, rim)
                            * (30.0f + 30.0f * fbm(point.x, point.y, 45.0f, 5, 202));
    const float flat = distanceToFlat(point, rail);
    const float hillRise = smoothstep01(0.0f, kHillRise, flat);
    const float mountainRise = smoothstep01(0.0f, kMountainRise, flat);

    return -kGroundBelowFloors + hillRise * hills + mountainRise * mountains;
}

// Холмы квартала "Холмы" поверх ровного: холм под террасы, вершина под
// водную эрозию, плато с обрывом под осыпь и холм с ущельем к устью пещеры.
float hillsShape(const Vec2& point)
{
    const Vec2 centre(kHillsAt.x, kHillsAt.z);
    const auto at = [&](const Vec3& local) {
        return centre + Vec2(local.x, local.z);
    };
    const float terraced = 9.0f * gaussian(point - at(kTerracedHill), Vec2(6.5f));
    // Вершина с гребнями: эрозия прорежет по ним промоины.
    const float ridges = 0.75f + 0.5f * fbm(point.x, point.y, 6.0f, 3, 303);
    const float peak = 15.0f * gaussian(point - at(kErodedPeak), Vec2(5.5f)) * ridges;
    // Плато 12 x 6 м высотой 6 м с почти отвесным краем.
    const Vec2 fromCliff = glm::abs(point - at(kCliff)) - Vec2(6.0f, 3.0f);
    const float plateau = 6.0f * (1.0f - smoothstep01(0.0f, 0.6f, glm::length(glm::max(fromCliff, Vec2(0.0f)))));
    // Холм пещеры; перед устьем - ущелье шириной в тоннель, по нему входят.
    float cave = 7.5f * gaussian(point - at(kCaveHill), Vec2(6.5f, 5.0f));
    const Vec2 mouth = at(kCaveMouth);
    if (point.y < mouth.y + 0.5f) {
        cave *= smoothstep01(kCaveWidth * 0.6f, kCaveWidth * 1.4f, std::abs(point.x - mouth.x));
    }

    return terraced + peak + plateau + cave;
}

// Пещера квартала "Холмы": тоннель из фигур блокаута под холмом, с полом,
// стенами, потолком и фонарём в глубине. Дыру в ландшафте над устьем режут
// её меши (addWorldTerrain).
void buildHills(const Generator& generator, Node3D& area)
{
    Node3D& cave = at(area, "Cave", kCaveMouth);
    const ResourceId stone = builtin::kBlockoutGreyMaterial;
    const float half = kCaveWidth * 0.5f;
    constexpr float kThick = 0.3f;
    block(
        cave,
        "Floor",
        BlockoutKind::Box,
        {kCaveWidth + 2.0f * kThick, 0.2f, kCaveLength},
        {0.0f, -0.2f, kCaveLength * 0.5f},
        stone
    );
    for (const float side : {-1.0f, 1.0f}) {
        block(
            cave,
            side < 0.0f ? "Wall Left" : "Wall Right",
            BlockoutKind::Box,
            {kThick, kCaveHeight, kCaveLength},
            {side * (half + kThick * 0.5f), 0.0f, kCaveLength * 0.5f},
            stone
        );
    }
    block(
        cave,
        "Ceiling",
        BlockoutKind::Box,
        {kCaveWidth + 2.0f * kThick, kThick, kCaveLength},
        {0.0f, kCaveHeight, kCaveLength * 0.5f},
        stone
    );
    block(
        cave,
        "Back",
        BlockoutKind::Box,
        {kCaveWidth, kCaveHeight, kThick},
        {0.0f, 0.0f, kCaveLength - kThick * 0.5f},
        stone
    );
    auto& lantern = at<PointLight3D>(cave, "Lantern", {0.0f, 2.0f, kCaveLength - 1.5f});
    lantern.setColor({1.0f, 0.75f, 0.45f});
    lantern.setIntensity(120.0f);
    lantern.setRange(9.0f);

    const Vec3 sign(0.0f, 0.0f, -kHillsArea.z * 0.5f + 4.0f);
    hint(generator, area, "Hills Hint", sign, {8.0f, 3.0f, 5.0f}, "showcase.hint.hills");
    hint(
        generator,
        area,
        "Terraces Hint",
        kTerracedHill + Vec3(9.0f, 0.0f, -6.0f),
        {6.0f, 3.0f, 6.0f},
        "showcase.hint.terraces"
    );
    hint(
        generator,
        area,
        "Erosion Hint",
        kErodedPeak + Vec3(-9.0f, 0.0f, -4.0f),
        {6.0f, 3.0f, 6.0f},
        "showcase.hint.erosion"
    );
    hint(generator, area, "Scree Hint", kCliff + Vec3(8.0f, 0.0f, -2.0f), {6.0f, 3.0f, 6.0f}, "showcase.hint.scree");
    hint(generator, area, "Layers Hint", Vec3(0.0f, 0.0f, 2.0f), {6.0f, 3.0f, 6.0f}, "showcase.hint.layers");
    hint(generator, area, "Cave Hint", kCaveMouth + Vec3(0.0f, 0.0f, -2.5f), {4.0f, 3.0f, 4.0f}, "showcase.hint.cave");
}

// Лес: поляна среди рощ. Вблизи видно растительность: траву и цветы -
// мелочь ландшафта, деревья и кусты - экземпляры одного Foliage на весь
// мир (addWorldFoliage), с уровнями детализации и импостерами вдали. По
// краю поляны деревья, которые рубит удар.
constexpr Vec3 kForestZone{40.0f, 6.0f, 40.0f};

void buildForest(const Generator& generator, Node3D& area)
{
    abilityZone(generator, area, "Punch Zone", kForestZone, "PlayerPunch");
    hint(generator, area, "Forest Hint", {10.0f, 0.0f, -4.0f}, {6.0f, 3.0f, 6.0f}, "showcase.hint.forest");
    hint(generator, area, "Distance Hint", {2.0f, 0.0f, 6.0f}, {6.0f, 3.0f, 6.0f}, "showcase.hint.forestDistance");
    hint(generator, area, "Grass Hint", {2.0f, 0.0f, -8.0f}, {6.0f, 3.0f, 6.0f}, "showcase.hint.grass");
    hint(generator, area, "Chop Hint", {-9.0f, 0.0f, 0.0f}, {6.0f, 3.0f, 8.0f}, "showcase.hint.chop");
}

// Ветер мира: одна глобальная зона с порывами и вихрями и звук ветра,
// громкость которого идёт за ветром у слушателя (скрипт WindSound).
void addWorldWind(const Generator& generator, Node& root)
{
    Node3D& node = at(root, "World Wind", Vec3(0.0f, 0.0f, 0.0f));
    node.transform().setRotationDegrees({0.0f, 60.0f, 0.0f});
    auto& wind = node.addComponent<WindZone>();
    wind.speed = 3.0f;
    wind.gustStrength = 0.8f;
    wind.gustFrequency = 8.0f;
    wind.gustScale = 25.0f;
    wind.turbulence = 0.25f;
    wind.turbulenceScale = 12.0f;
    auto& sound = node.addComponent<AudioSource>();
    sound.setClip(generator.sound("Wind"));
    sound.setLoop(true);
    SpatialSound flat = sound.spatialSound();
    flat.spatial = 0.0f;
    sound.setSpatialSound(flat);
    generator.script(node, "WindSound", {{"fullSpeed", 12.0f}, {"maxVolume", 0.7f}});
}

// Ткань в квартале "Ветер": флаг у мины (его дёргает взрыв), штора под
// перекладиной в ветре мира, верёвка между столбами и свободно висящая.
void buildCloth(const Generator& generator, Node3D& area)
{
    const Assets& assets = generator.assets;
    constexpr auto kRow = static_cast<int>(kClothGridSegments) + 1;
    // Ткань из встроенного меша 1 x 1 в плоскости XZ; стоймя верхний ряд
    // (вершины 0..kRow-1) вверху, левый столбец - вершины v * kRow.
    const auto cloth = [&](const std::string& name,
                           ResourceId material,
                           const Vec3& position,
                           const Vec3& size,
                           editor::ClothPreset preset) -> Cloth& {
        Node3D& node = meshNode(area, name, builtin::kClothMesh, material, position);
        node.transform().setRotationDegrees({90.0f, 0.0f, 0.0f});
        node.transform().setScale({size.x, 1.0f, size.y});
        auto& result = node.addComponent<Cloth>();
        editor::applyClothPreset(result, preset);

        return result;
    };

    // Флаг 2 x 1.2 м на древке у мины: край у древка закреплён.
    block(
        area,
        "Flag Pole",
        BlockoutKind::Cylinder,
        {0.12f, 4.5f, 0.12f},
        {4.0f, 2.25f, -4.0f},
        builtin::kBlockoutDarkMaterial
    );
    Cloth& flag = cloth("Flag", assets.flagCloth, {5.06f, 3.8f, -4.0f}, {2.0f, 1.2f, 0.0f}, editor::ClothPreset::Flag);
    std::vector<float> pole(static_cast<std::size_t>(kRow * kRow), kFreeWeight);
    for (int v = 0; v < kRow; ++v) {
        pole[static_cast<std::size_t>(v * kRow)] = kPinnedWeight;
    }
    flag.setPinWeights(pole);

    // Штора 3 x 2.6 м под перекладиной: верхний ряд закреплён.
    block(
        area,
        "Curtain Bar",
        BlockoutKind::Box,
        {3.4f, 0.1f, 0.1f},
        {-3.0f, 3.0f, -13.0f},
        builtin::kBlockoutDarkMaterial
    );
    for (const float x : {-4.65f, -1.35f}) {
        block(
            area,
            x < -3.0f ? "Curtain Post Left" : "Curtain Post Right",
            BlockoutKind::Box,
            {0.1f, 3.0f, 0.1f},
            {x, 1.5f, -13.0f},
            builtin::kBlockoutDarkMaterial
        );
    }
    Cloth& curtain = cloth(
        "Curtain",
        assets.curtainCloth,
        {-3.0f, 1.65f, -13.0f},
        {3.0f, 2.6f, 0.0f},
        editor::ClothPreset::Curtain
    );
    std::vector<float> top(static_cast<std::size_t>(kRow), kPinnedWeight);
    curtain.setPinWeights(top);

    // Верёвка между столбами с запасом в пятую часть и свободно висящая.
    for (const float z : {-3.0f, 4.0f}) {
        block(
            area,
            z < 0.0f ? "Rope Post Far" : "Rope Post Near",
            BlockoutKind::Box,
            {0.2f, 2.6f, 0.2f},
            {17.0f, 1.3f, z},
            builtin::kBlockoutDarkMaterial
        );
    }
    const auto addRope = [&](const editor::RopeSettings& settings) {
        std::unique_ptr<Node> made = editor::buildRope(settings, {});
        REQUIRE(made);
        made->getComponent<MeshRenderer>()->setMaterials({{assets.ropeMaterial}});
        area.addChild(std::move(made));
    };
    addRope(
        {.name = "Rope", .start = {17.0f, 2.55f, -3.0f}, .end = {17.0f, 2.55f, 4.0f}, .slack = 0.2f, .radius = 0.02f}
    );
    block(
        area,
        "Hook Beam",
        BlockoutKind::Box,
        {0.2f, 0.2f, 1.6f},
        {17.0f, 3.5f, 7.0f},
        builtin::kBlockoutDarkMaterial
    );
    block(
        area,
        "Hook Post",
        BlockoutKind::Box,
        {0.2f, 3.5f, 0.2f},
        {17.0f, 1.75f, 7.7f},
        builtin::kBlockoutDarkMaterial
    );
    addRope(
        {.name = "Hanging Rope",
         .start = {17.0f, 3.4f, 6.4f},
         .end = {17.0f, 1.0f, 6.4f},
         .slack = 0.0f,
         .radius = 0.03f,
         .attachEnd = false}
    );

    hint(generator, area, "Cloth Hint", {10.0f, 0.0f, 0.0f}, {6.0f, 3.0f, 4.0f}, "showcase.hint.cloth");
}

// Квартал "Ветер": луг, где видно ветер мира, взрыв ветра раз в пять
// секунд, сквозняк полосой, две трубы - дым с модулем ветра и без, и
// столбы с текстурами шума.
void buildWind(const Generator& generator, Node3D& area)
{
    const Assets& assets = generator.assets;
    hint(generator, area, "Wind Hint", {0.0f, 0.0f, 14.0f}, {8.0f, 3.0f, 6.0f}, "showcase.hint.wind");

    // Взрыв: зона-сфера дует от центра, скрипт раз в 5 секунд поднимает её
    // скорость и роняет обратно; звук ветра мира слышит тот же порыв.
    Node3D& blast = at(area, "Blast", {0.0f, 0.0f, 0.0f});
    auto& burst = blast.addComponent<WindZone>();
    burst.shape = {.type = ZoneShapeType::Sphere, .radius = 3.0f, .blendDistance = 7.0f};
    burst.radial = true;
    burst.speed = 0.0f;
    burst.turbulence = 0.15f;
    burst.gustStrength = 0.0f;
    generator.script(blast, "WindPulse", {{"period", 5.0f}, {"burst", 1.2f}, {"blastSpeed", 14.0f}});
    block(blast, "Mine", BlockoutKind::Cylinder, {0.6f, 0.15f, 0.6f}, Vec3(0.0f), builtin::kBlockoutOrangeMaterial);
    hint(generator, area, "Blast Hint", {0.0f, 0.0f, 5.0f}, {6.0f, 3.0f, 4.0f}, "showcase.hint.blast");

    // Сквозняк: коробка, в которой к ветру мира добавляется свой, сильный.
    Node3D& draught = at(area, "Draught", {-11.0f, 0.0f, -6.0f});
    auto& gap = draught.addComponent<WindZone>();
    gap.shape = {.type = ZoneShapeType::Box, .size = {5.0f, 4.0f, 16.0f}, .blendDistance = 1.5f};
    gap.speed = 9.0f;
    gap.turbulence = 0.4f;
    gap.gustStrength = 0.3f;
    for (const float z : {-8.5f, 8.5f}) {
        block(
            draught,
            z < 0.0f ? "Gate Far" : "Gate Near",
            BlockoutKind::Box,
            {5.0f, 0.3f, 0.3f},
            {0.0f, 2.2f, z},
            builtin::kBlockoutDarkMaterial
        );
    }
    hint(generator, area, "Draught Hint", {-11.0f, 0.0f, 4.0f}, {6.0f, 3.0f, 4.0f}, "showcase.hint.draught");

    // Трубы: одинаковый дым, у левой с модулем ветра, у правой без.
    for (const auto& [name, x, effect] : std::vector<std::tuple<std::string, float, ResourceId>>{
             {"Chimney Wind", 9.0f, assets.smoke},
             {"Chimney Still", 13.0f, assets.stillSmoke},
         }) {
        Node3D& chimney = block(
            area,
            name,
            BlockoutKind::Box,
            {1.0f, 3.0f, 1.0f},
            {x, 1.5f, -10.0f},
            builtin::kBlockoutDarkMaterial
        );
        addEmitter(chimney, "Smoke", effect, {0.0f, 1.7f, 0.0f});
    }
    hint(generator, area, "Smoke Hint", {11.0f, 0.0f, -6.0f}, {7.0f, 3.0f, 4.0f}, "showcase.hint.windSmoke");

    // Столбы шума: текстура цвета из общего шума Clouds, камни картой
    // нормалей из ячеистого шума, хребты из Ridged.
    for (const auto& [name, x, material] : std::vector<std::tuple<std::string, float, ResourceId>>{
             {"Noise Clouds", 7.0f, assets.noiseCloudsMaterial},
             {"Noise Stones", 11.0f, assets.noiseStonesMaterial},
             {"Noise Ridges", 15.0f, assets.noiseRidgesMaterial},
         }) {
        block(area, name, BlockoutKind::Box, {2.0f, 3.0f, 2.0f}, {x, 1.5f, 9.0f}, material);
    }
    hint(generator, area, "Noise Hint", {11.0f, 0.0f, 5.0f}, {9.0f, 3.0f, 4.0f}, "showcase.hint.noise");
    buildCloth(generator, area);
}

// Участок сетки высот field (side отсчётов через step) вокруг точки мира
// centre стороной size для эрозии; force - сила кисти, гаснет к краю.
editor::ErosionGrid erosionGrid(
    const std::vector<float>& field,
    int side,
    float step,
    const Vec2& corner,
    const Vec2& centre,
    float size,
    TerrainRegion& region
)
{
    const auto index = [&](float world) {
        return static_cast<int>(std::round(world / step));
    };
    region = {
        .x = index(centre.x - size * 0.5f - corner.x),
        .z = index(centre.y - size * 0.5f - corner.y),
        .width = index(size),
        .height = index(size),
    };
    editor::ErosionGrid grid{.width = region.width, .height = region.height, .step = step};
    for (int z = 0; z < region.height; ++z) {
        for (int x = 0; x < region.width; ++x) {
            grid.heights.push_back(field[static_cast<std::size_t>((region.z + z) * side + region.x + x)]);
            const Vec2 offset = Vec2(static_cast<float>(x), static_cast<float>(z))
                                    / Vec2(static_cast<float>(region.width))
                                - 0.5f;
            grid.force.push_back(1.0f - smoothstep01(0.3f, 0.5f, std::max(std::abs(offset.x), std::abs(offset.y))));
        }
    }

    return grid;
}

void putErosionGrid(std::vector<float>& field, int side, const TerrainRegion& region, const editor::ErosionGrid& grid)
{
    for (int z = 0; z < region.height; ++z) {
        for (int x = 0; x < region.width; ++x) {
            field[static_cast<std::size_t>(
                (region.z + z) * side + region.x + x
            )] = grid.heights[static_cast<std::size_t>(z * region.width + x)];
        }
    }
}

// Растительность мира одним Foliage: рощи сосен и дубов на холмах между
// кварталами (сосны - выше и ближе к горам), кусты у края ровного, и
// деревья по краю поляны "Леса" - их можно срубить ударом. Ни на
// площадках, ни на дорогах, ни на крутом, ни на снегу.
template <typename GroundAt>
void addWorldFoliage(const Generator& generator, Scene& scene, const RailLine& rail, const GroundAt& groundAt)
{
    const Assets& assets = generator.assets;
    FoliageData data;
    data.kinds = {
        {.prefab = {assets.pine}},
        {.prefab = {assets.oak}},
        {.prefab = {assets.bush}, .maxDistance = 150.0f},
    };
    const float half = kTerrainSide * 0.5f - kTreeClearance;
    const auto slopeAt = [&](const Vec2& point) {
        constexpr float kProbe = 1.0f;
        const float dx = groundAt(point + Vec2(kProbe, 0.0f)) - groundAt(point - Vec2(kProbe, 0.0f));
        const float dz = groundAt(point + Vec2(0.0f, kProbe)) - groundAt(point - Vec2(0.0f, kProbe));

        return glm::degrees(std::atan(std::sqrt(dx * dx + dz * dz) / (2.0f * kProbe)));
    };
    const auto inHills = [](const Vec2& point) {
        const Vec2 outside = glm::abs(point - Vec2(kHillsAt.x, kHillsAt.z)) - Vec2(kHillsArea.x, kHillsArea.z) * 0.5f;
        return outside.x < kTreeClearance && outside.y < kTreeClearance;
    };
    const auto plant = [&](const Vec2& point, std::uint32_t kind, float turn, float scale) {
        data.instances.push_back({
            .position = Vec3(point.x, groundAt(point) - 0.05f, point.y),
            .rotation = glm::angleAxis(turn * glm::two_pi<float>(), math::kWorldUp),
            .scale = scale,
            .kind = kind,
        });
    };
    const auto grid = [&](float stepSize, std::uint32_t seed, const auto& choose) {
        const int cells = static_cast<int>(2.0f * half / stepSize);
        for (int z = 0; z < cells; ++z) {
            for (int x = 0; x < cells; ++x) {
                const Vec2 jitter(latticeValue(x, z, seed), latticeValue(x, z, seed + 1));
                const Vec2 point = Vec2(-half)
                                   + (Vec2(static_cast<float>(x), static_cast<float>(z)) + jitter) * stepSize;
                if (inHills(point) || slopeAt(point) > kTreeSlope || groundAt(point) > kMountainSnow - kSnowFade) {
                    continue;
                }
                choose(point, distanceToFlat(point, rail), latticeValue(x, z, seed + 2), latticeValue(x, z, seed + 3));
            }
        }
    };
    grid(kTreeStep, 601, [&](const Vec2& point, float flat, float pick, float size) {
        const float rim = std::max(std::abs(point.x), std::abs(point.y));
        const float grove = fbm(point.x, point.y, 55.0f, 3, 404)
                            - 0.15f * smoothstep01(kMountainsFrom, kMountainsFull, rim);
        if (flat < kTreeClearance || grove < kGroveThreshold) {
            return;
        }
        const bool pine = groundAt(point) > 10.0f || pick < smoothstep01(60.0f, kMountainsFrom, rim);
        plant(point, pine ? kPineKind : kOakKind, size, 0.8f + 0.5f * size);
    });
    grid(kBushStep, 701, [&](const Vec2& point, float flat, float pick, float size) {
        if (flat < 1.5f || flat > 9.0f || pick > 0.35f) {
            return;
        }
        plant(point, kBushKind, size, 0.7f + 0.6f * size);
    });
    // Опушка поляны "Леса": кольцо деревьев у края, до них дойти и ударить.
    constexpr int kEdgeTrees = 14;
    for (int i = 0; i < kEdgeTrees; ++i) {
        const float angle = glm::two_pi<float>() * static_cast<float>(i) / kEdgeTrees;
        const Vec2 point = Vec2(kForestAt.x, kForestAt.z) + Vec2(std::cos(angle), std::sin(angle)) * 14.0f;
        plant(point, i % 2 == 0 ? kPineKind : kOakKind, latticeValue(i, 0, 801), 0.9f + 0.3f * latticeValue(i, 1, 801));
    }

    REQUIRE(writeFoliageFile(kShowcase / kFoliageFile, data));
    Node3D& vegetation = at(*scene.root(), "Vegetation", Vec3(0.0f));
    vegetation.addComponent<Foliage>().data = {generator.add(kFoliageFile)};
}

// Ландшафт под всем миром: высоты, эрозия и террасы квартала "Холмы",
// слои по склону, высоте и дорогам, дыра над устьем пещеры по её мешам.
void addWorldTerrain(const Generator& generator, Scene& scene)
{
    TerrainSettings settings;
    settings.size = kTerrainSide;
    settings.resolution = kTerrainResolution;
    settings.weightResolution = kTerrainWeightResolution;
    settings.minHeight = kTerrainMinHeight;
    settings.maxHeight = kTerrainMaxHeight;
    for (const ResourceId layer : generator.assets.terrainLayers) {
        settings.layers.push_back({layer});
    }
    TerrainData data = makeTerrain(settings);
    const int side = terrainSamples(settings);
    const float step = kTerrainSide / static_cast<float>(kTerrainResolution);
    const Vec2 corner(-kTerrainSide * 0.5f);
    const auto worldOfSample = [&](int x, int z) {
        return corner + Vec2(static_cast<float>(x), static_cast<float>(z)) * step;
    };

    scene.updateTransforms();
    const RailLine rail = railLine(scene);
    std::vector<float> field(static_cast<std::size_t>(side * side));
    for (int z = 0; z < side; ++z) {
        for (int x = 0; x < side; ++x) {
            const Vec2 point = worldOfSample(x, z);
            field[static_cast<std::size_t>(z * side + x)] = worldGroundHeight(point, rail) + hillsShape(point);
        }
    }
    const Vec2 hills(kHillsAt.x, kHillsAt.z);
    // Террасы: ступени по 1.5 м, две трети ступени - ровная площадка.
    const Vec2 terraced = hills + Vec2(kTerracedHill.x, kTerracedHill.z);
    for (int z = 0; z < side; ++z) {
        for (int x = 0; x < side; ++x) {
            const Vec2 point = worldOfSample(x, z);
            if (glm::length(point - terraced) < 14.0f) {
                float& height = field[static_cast<std::size_t>(z * side + x)];
                height = editor::terraceHeight(height, 1.5f, 0.65f);
            }
        }
    }
    // Вода прорезает промоины на вершине, осыпь ложится под обрывом плато.
    TerrainRegion region;
    editor::ErosionGrid
        peak = erosionGrid(field, side, step, corner, hills + Vec2(kErodedPeak.x, kErodedPeak.z), 24.0f, region);
    editor::erodeHydraulic(peak, 8.0f, 7);
    putErosionGrid(field, side, region, peak);
    editor::ErosionGrid cliff = erosionGrid(field, side, step, corner, hills + Vec2(kCliff.x, kCliff.z), 24.0f, region);
    editor::erodeThermal(cliff, 34.0f, 4.0f);
    putErosionGrid(field, side, region, cliff);
    for (std::size_t i = 0; i < field.size(); ++i) {
        data.heights[i] = terrainHeightValue(settings, field[i]);
    }

    // Слои по текселям: снег выше своего порога, камень на крутом, грунт на
    // дорогах, остальное - трава.
    const int texels = kTerrainWeightResolution;
    const float texel = kTerrainSide / static_cast<float>(texels);
    const auto heightAt = [&](const Vec2& point) {
        const Vec2 grid = glm::clamp((point - corner) / step, Vec2(0.0f), Vec2(static_cast<float>(side - 1)));
        return field[static_cast<std::size_t>(static_cast<int>(grid.y) * side + static_cast<int>(grid.x))];
    };
    for (int z = 0; z < texels; ++z) {
        for (int x = 0; x < texels; ++x) {
            const Vec2 point = corner + (Vec2(static_cast<float>(x), static_cast<float>(z)) + 0.5f) * texel;
            const float height = heightAt(point);
            const float dx = heightAt(point + Vec2(texel, 0.0f)) - heightAt(point - Vec2(texel, 0.0f));
            const float dz = heightAt(point + Vec2(0.0f, texel)) - heightAt(point - Vec2(0.0f, texel));
            const float slope = glm::degrees(std::atan(std::sqrt(dx * dx + dz * dz) / (2.0f * texel)));
            const Vec2 fromHills = glm::abs(point - hills) - Vec2(kHillsArea.x, kHillsArea.z) * 0.5f;
            const float snowLine = fromHills.x < 0.0f && fromHills.y < 0.0f ? kPeakSnow : kMountainSnow;
            const float snow = smoothstep01(snowLine, snowLine + kSnowFade, height);
            const float rock = smoothstep01(kRockSlopeFrom, kRockSlopeFull, slope) * (1.0f - snow);
            const float dirt = roadAt(point, rail) * (1.0f - snow - rock);
            const float weights[] = {1.0f - snow - rock - dirt, rock, dirt, snow};
            int given = 0;
            for (int layer = kSnowLayer; layer >= kGrassLayer; --layer) {
                const int value = layer == kGrassLayer
                                      ? kFullTerrainWeight - given
                                      : static_cast<int>(std::round(weights[layer] * kFullTerrainWeight));
                data.weights[static_cast<std::size_t>(layer)]
                            [static_cast<std::size_t>(z * texels + x)] = static_cast<std::uint8_t>(value);
                given += value;
            }
        }
    }

    // Трава растёт на траве (вес слоя), но не на площадках кварталов со
    // своим полом; цветы - пятнами по шуму на той же траве.
    settings.details = {
        TerrainDetail{
            .mesh = {generator.assets.grassMesh},
            .material = {generator.assets.grassMaterial},
            .density = 3.0f,
            .width = {0.8f, 1.4f},
            .height = {0.25f, 0.5f},
            .tintFrom = {0.75f, 0.85f, 0.6f},
            .tintTo = {1.1f, 1.05f, 0.75f},
            .fadeStart = 30.0f,
            .fadeEnd = 45.0f,
            .alignToNormal = 0.6f,
        },
        TerrainDetail{
            .mesh = {generator.assets.flowersMesh},
            .material = {generator.assets.flowersMaterial},
            .density = 1.0f,
            .width = {0.8f, 1.2f},
            .height = {0.3f, 0.5f},
            .tintFrom = {1.0f, 0.8f, 0.1f},
            .tintTo = {0.75f, 0.5f, 1.0f},
            .fadeStart = 25.0f,
            .fadeEnd = 40.0f,
            .alignToNormal = 0.6f,
        },
    };
    settings.detailResolution = kTerrainWeightResolution;
    data.settings = settings;
    data.densities.assign(
        settings.details.size(),
        std::vector<std::uint8_t>(static_cast<std::size_t>(texels * texels), 0)
    );
    const auto onFloor = [](const Vec2& point) {
        return std::ranges::any_of(kWorldAreas, [&](const WorldArea& area) {
            const Vec2 outside = glm::abs(point - Vec2(area.at.x, area.at.z)) - Vec2(area.size.x, area.size.z) * 0.5f;
            return !area.wild && outside.x < 0.5f && outside.y < 0.5f;
        });
    };
    for (int z = 0; z < texels; ++z) {
        for (int x = 0; x < texels; ++x) {
            const Vec2 point = corner + (Vec2(static_cast<float>(x), static_cast<float>(z)) + 0.5f) * texel;
            const auto index = static_cast<std::size_t>(z * texels + x);
            if (onFloor(point)) {
                continue;
            }
            const float grass = static_cast<float>(data.weights[static_cast<std::size_t>(kGrassLayer)][index])
                                / static_cast<float>(kFullTerrainWeight);
            const float patch = smoothstep01(0.55f, 0.7f, fbm(point.x, point.y, 9.0f, 2, 505));
            const auto density = [](float share) {
                return static_cast<std::uint8_t>(std::round(share * static_cast<float>(kFullTerrainDensity)));
            };
            data.densities[kGrassDetail][index] = density(grass);
            data.densities[kFlowersDetail][index] = density(grass * patch);
        }
    }

    // Дыра над устьем пещеры: где её меши проходят сквозь землю.
    Node* cave = scene.root()->find("Hills/Cave");
    REQUIRE(cave);
    std::vector<Vec3> triangles;
    const Vec3 origin(corner.x, 0.0f, corner.y);
    for (const auto& child : cave->children()) {
        const auto* renderer = child->getComponent<MeshRenderer>();
        const auto* node = dynamic_cast<const Node3D*>(child.get());
        const MeshData* mesh = renderer ? generator.services.resources().find<MeshData>(renderer->drawnMesh().id)
                                        : nullptr;
        if (!node || !mesh) {
            continue;
        }
        for (const std::uint32_t index : mesh->indices) {
            triangles.push_back(Vec3(node->worldMatrix() * Vec4(mesh->vertices[index].position, 1.0f)) - origin);
        }
    }
    REQUIRE_FALSE(triangles.empty());
    const auto holes = editor::meshHoleTerrain(data, triangles, 0.2f, true);
    REQUIRE(holes);
    REQUIRE(setTerrainHoles(data, holes->region, holes->holes));

    TerrainFileWriter writer;
    REQUIRE(writer.write(kShowcase / kTerrainFile, data));
    Node3D& ground = at(*scene.root(), "Terrain", origin);
    ground.addComponent<Terrain>().data = {generator.add(kTerrainFile)};
    ground.addComponent<TerrainCollider>();

    // Высота земли между отсчётами - по прямой, чтобы деревья не висели.
    const auto groundAt = [&](const Vec2& point) {
        const Vec2 grid = glm::clamp((point - corner) / step, Vec2(0.0f), Vec2(static_cast<float>(side - 2)));
        const auto x = static_cast<int>(grid.x);
        const auto z = static_cast<int>(grid.y);
        const Vec2 share = grid - Vec2(static_cast<float>(x), static_cast<float>(z));
        const auto sample = [&](int dx, int dz) {
            return field[static_cast<std::size_t>((z + dz) * side + x + dx)];
        };

        return glm::mix(
            glm::mix(sample(0, 0), sample(1, 0), share.x),
            glm::mix(sample(0, 1), sample(1, 1), share.x),
            share.y
        );
    };
    addWorldFoliage(generator, scene, rail, groundAt);
}

// Машина, в которую садится игрок: заготовка preset (цвет кузова body)
// стоит колёсами на земле в position, носом по yawDegrees; E сажает за руль
// (DriverSeat), камера - риг позади машины.
Node3D& addDrivable(
    const Generator& generator,
    Scene& scene,
    Node3D& parent,
    editor::VehiclePreset preset,
    const std::string& name,
    const Vec3& position,
    float yawDegrees,
    ResourceId body
)
{
    std::unique_ptr<Node> built = editor::buildVehicle({.name = name, .preset = preset});
    auto& car = static_cast<Node3D&>(parent.addChild(std::move(built)));
    car.transform().setPosition(position + math::kWorldUp * editor::vehicleRideHeight(preset));
    car.transform().setRotationDegrees({0.0f, yawDegrees, 0.0f});
    if (auto* shell = car.find("Body")) {
        shell->getComponent<MeshRenderer>()->setMaterials({{body}});
    }
    forEachInBranch(car, [&](Node& node) {
        if (node.name() == "Model") {
            node.getComponent<MeshRenderer>()->setMaterials({{generator.assets.tyre}});
        }
    });
    // За рулём работают вождение, обзор и клавиша взаимодействия (выйти).
    auto& context = car.addComponent<InputContext>();
    context.setGroups({
        std::string(kVehicleInputGroup),
        std::string(kCameraInputGroup),
        std::string(kGameplayInputGroup),
    });
    context.setPriority(kDrivingContextPriority);
    auto& press = car.addComponent<Interactable>();
    press.setPrompt("showcase.prompt.drive");
    Node3D& rig = at(*scene.root(), name + " Rig", worldOf(car, Vec3(0.0f, 3.0f, 8.0f)));
    auto& follow = rig.addComponent<ThirdPersonCamera>();
    follow.setTarget({car.id()});
    follow.setDistance(preset == editor::VehiclePreset::Truck ? 12.0f : 7.0f);
    follow.setPivotOffset({0.0f, 1.2f, 0.0f});
    follow.setPriority(-1);
    Component& seat = generator.script(
        car,
        "DriverSeat",
        {{"rig", NodeRef{rig.id()}}, {"exitOffset", Vec3(-kExitSide, 0.0f, 0.0f)}}
    );
    connect(press, "onInteract", seat, "enter", generator.registry);

    return car;
}

// Полигон квартала "Транспорт" (запад квартала): трамплины, бугры,
// стиральная доска, помост с ямами и конусы.
void buildTestGround(Node3D& area)
{
    Node3D& ground = at(area, "Test Ground", {-50.0f, 0.0f, 0.0f});
    const ResourceId ramp = builtin::kBlockoutOrangeMaterial;
    const ResourceId dark = builtin::kBlockoutDarkMaterial;
    const ResourceId grey = builtin::kBlockoutGreyMaterial;
    // Скат блокаута поднимается вдоль +Z: на север (-Z) въезжают развёрнутые.
    const auto northRamp = [&](const std::string& name, const Vec3& size, const Vec3& position) {
        block(ground, name, BlockoutKind::Ramp, size, position, ramp)
            .transform()
            .setRotationDegrees({0.0f, 180.0f, 0.0f});
    };
    // Трамплин (верх на z = 16) и приземление через просвет 6 м (верх на z = 10).
    northRamp("Jump", {5.0f, 1.6f, 8.0f}, {-10.0f, 0.0f, 20.0f});
    block(ground, "Landing", BlockoutKind::Ramp, {5.0f, 1.6f, 10.0f}, {-10.0f, 0.0f, 5.0f}, ramp);
    northRamp("Kicker", {4.0f, 0.5f, 3.0f}, {-2.0f, 0.0f, 22.0f});

    // Бугры: лежачие цилиндры поперёк пути, наполовину в полу, всё выше.
    // Повёрнутый на четверть круга цилиндр лежит от узла к -X.
    for (int i = 0; i < 6; ++i) {
        const float radius = 0.1f + 0.04f * static_cast<float>(i);
        Node3D& bump = block(
            ground,
            "Bump " + std::to_string(i + 1),
            BlockoutKind::Cylinder,
            {2.0f * radius, 5.0f, 2.0f * radius},
            {6.0f, 0.0f, 24.0f - 3.0f * static_cast<float>(i)},
            dark
        );
        bump.transform().setRotationDegrees({0.0f, 0.0f, 90.0f});
    }

    // Стиральная доска: частые низкие планки.
    for (int i = 0; i < 24; ++i) {
        block(
            ground,
            "Washboard " + std::to_string(i + 1),
            BlockoutKind::Box,
            {5.0f, 0.06f, 0.3f},
            {12.0f, 0.0f, 20.0f - 0.8f * static_cast<float>(i)},
            grey
        );
    }

    // Помост 0.3 м с ямами: полосы с выпавшими кусками, въезд и съезд скатами.
    constexpr float kDeck = 0.3f;
    northRamp("Deck Ramp Up", {5.0f, kDeck, 2.0f}, {-10.0f, 0.0f, -12.0f});
    block(ground, "Deck Ramp Down", BlockoutKind::Ramp, {5.0f, kDeck, 2.0f}, {-10.0f, 0.0f, -30.0f}, ramp);
    for (int lane = 0; lane < 5; ++lane) {
        // Яма в каждой полосе на своём месте: машину качает то одним, то другим колесом.
        const float hole = -16.0f - 2.7f * static_cast<float>((lane * 2) % 5);
        const float x = -12.0f + static_cast<float>(lane);
        // Помост от z = -13 до -29, яма - метр вокруг hole.
        const float nearEnd = hole + 0.5f;
        const float farEnd = hole - 0.5f;
        block(
            ground,
            "Deck " + std::to_string(lane + 1) + "a",
            BlockoutKind::Box,
            {1.0f, kDeck, -13.0f - nearEnd},
            {x, 0.0f, (-13.0f + nearEnd) * 0.5f},
            grey
        );
        block(
            ground,
            "Deck " + std::to_string(lane + 1) + "b",
            BlockoutKind::Box,
            {1.0f, kDeck, farEnd + 29.0f},
            {x, 0.0f, (farEnd - 29.0f) * 0.5f},
            grey
        );
    }

    // Конусы для слалома: лёгкие тела, их сбивают.
    for (int i = 0; i < 8; ++i) {
        // Встроенный цилиндр (радиус 0.5, высота 2) сжат до 0.35 x 0.7 м.
        Node3D& cone = meshNode(
            ground,
            "Cone " + std::to_string(i + 1),
            builtin::kCylinderMesh,
            builtin::kBlockoutRedMaterial,
            {4.0f + (i % 2 == 0 ? -1.2f : 1.2f), 0.35f, -6.0f - 3.5f * static_cast<float>(i)}
        );
        cone.transform().setScale({0.35f, 0.35f, 0.35f});
        cone.addComponent<CylinderCollider>();
        cone.addComponent<RigidBody>().setMass(4.0f);
    }
}

// Гоночная трасса (восток квартала): кольцо-стадион дорогой по полу,
// линия старта на южной прямой с временем круга.
void buildRaceTrack(const Generator& generator, Node3D& area)
{
    Node3D& track = at(area, "Race Track", {20.0f, 0.0f, 0.0f});
    Node3D& road = at(track, "Road", {0.0f, 0.02f, 0.0f});
    road.addComponent<MeshRenderer>().setMaterials({{builtin::kBlockoutDarkMaterial}});
    auto& line = road.addComponent<Spline>();
    line.setClosed(true);
    line.setPoints({
        {.position = {-20.0f, 0.0f, 24.0f}},
        {.position = {5.0f, 0.0f, 24.0f}},
        {.position = {30.0f, 0.0f, 24.0f}},
        {.position = {43.0f, 0.0f, 17.0f}},
        {.position = {48.0f, 0.0f, 0.0f}},
        {.position = {43.0f, 0.0f, -17.0f}},
        {.position = {30.0f, 0.0f, -24.0f}},
        {.position = {5.0f, 0.0f, -24.0f}},
        {.position = {-20.0f, 0.0f, -24.0f}},
        {.position = {-33.0f, 0.0f, -17.0f}},
        {.position = {-38.0f, 0.0f, 0.0f}},
        {.position = {-33.0f, 0.0f, 17.0f}},
    });
    auto& surface = road.addComponent<SplineMesh>();
    surface.setScale({9.0f, 0.02f, 2.0f});
    surface.setSourceMesh({builtin::kCubeMesh});

    // Линия старта поперёк южной прямой: по ходу - на восток (+X).
    Node3D& start = at(track, "Start Line", {5.0f, 0.0f, 24.0f});
    start.transform().setRotationDegrees({0.0f, -90.0f, 0.0f});
    trigger(start, {10.0f, 3.0f, 1.0f});
    meshNode(start, "Stripe", builtin::kCubeMesh, builtin::kBlockoutFloorMaterial, {0.0f, 0.04f, 0.0f})
        .transform()
        .setScale({9.0f, 0.02f, 1.0f});
    generator.script(start, "LapTimer");
    hint(generator, track, "Track Hint", {5.0f, 0.0f, 24.0f}, {10.0f, 3.0f, 6.0f}, "showcase.hint.motorTrack");
}

// Квартал "Транспорт": полигон, трасса и машины на выбор у въезда.
void buildMotor(const Generator& generator, Scene& scene, Node3D& area)
{
    areaFloor(area, kMotorArea);
    buildTestGround(area);
    buildRaceTrack(generator, area);
    const struct {
        editor::VehiclePreset preset;
        const char* name;
        float x;
        ResourceId body;
    } lineup[] = {
        {editor::VehiclePreset::Car, "Car", -62.0f, generator.assets.carPaint},
        {editor::VehiclePreset::Truck, "Truck", -55.0f, generator.assets.truckPaint},
        {editor::VehiclePreset::Motorcycle, "Motorcycle", -49.0f, generator.assets.bikePaint},
        {editor::VehiclePreset::Tank, "Tank", -42.0f, generator.assets.tankPaint},
    };
    for (const auto& each : lineup) {
        addDrivable(generator, scene, area, each.preset, each.name, {each.x, 0.0f, 28.0f}, 0.0f, each.body);
    }
    hint(generator, area, "Pick Hint", {-52.0f, 0.0f, 28.0f}, {24.0f, 3.0f, 10.0f}, "showcase.hint.motorPick");
    hint(generator, area, "Ground Hint", {-50.0f, 0.0f, 10.0f}, {30.0f, 3.0f, 8.0f}, "showcase.hint.motorGround");
}

// Общий мир: деревня в середине, вокруг неё кварталы (мастерская, тир,
// рельсы, галерея видов, двор анимации, пути, двор стражников), всё под
// одним небом и с одним игроком; отражённый свет - у каждого квартала свой.
// Отдельные сцены - только с другим окружением или управлением, туда ведут
// порталы, а обратно игрок встаёт у них же (From ...).
void buildWorld(const Generator& generator, Scene& scene)
{
    editor::buildNewScene(scene, "World");
    Node& root = *scene.root();
    sceneLook(generator, scene);
    const PlayerRigs rigs = addPlayer(generator, scene, {0.0f, 0.1f, 6.0f});
    generator.script(*root.find("Player"), "Arrival");
    Node3D& abyss = at(root, "Abyss", {0.0f, -20.0f, 0.0f});
    trigger(abyss, {400.0f, 2.0f, 400.0f});
    abyss.addComponent<KillZone>();

    std::map<std::string, Node3D*, std::less<>> areas;
    for (const WorldArea& each : kWorldAreas) {
        areas[each.name] = &at(root, each.name, each.at);
        if (*each.sign) {
            areaSign(generator, root, *areas[each.name], each.size, each.sign);
        }
    }
    buildVillage(generator, scene, *areas.at("Village"), rigs);
    buildWorkshop(generator, scene, *areas.at("Workshop"), rigs);
    buildPaths(generator, scene, *areas.at("Paths"), rigs);
    buildLooks(generator, scene, *areas.at("Looks"), rigs);
    buildRails(generator, scene, *areas.at("Rails"), rigs);
    buildRange(generator, scene, *areas.at("Range"), rigs);
    buildYard(generator, scene, *areas.at("Yard"));
    buildAiYard(generator, scene, *areas.at("AI Yard"));
    buildHills(generator, *areas.at("Hills"));
    buildForest(generator, *areas.at("Forest"));
    buildWind(generator, *areas.at("Wind"));
    buildMotor(generator, scene, *areas.at("Motor"));
    // Машина у респавна: сесть и поехать сразу.
    addDrivable(
        generator,
        scene,
        *areas.at("Village"),
        editor::VehiclePreset::Car,
        "Village Car",
        {-6.0f, 0.0f, 12.0f},
        0.0f,
        generator.assets.carPaint
    );
    hint(
        generator,
        *areas.at("Village"),
        "Car Hint",
        {-6.0f, 0.0f, 12.0f},
        {6.0f, 3.0f, 8.0f},
        "showcase.hint.villageCar"
    );
    addWorldWind(generator, root);
    buildRailway(scene);
    addWorldTerrain(generator, scene);

    // Обратно из отдельных сцен - у их порталов, лицом от арки.
    at(root, kFromSunset, kVillageAt + Vec3(0.0f, 0.1f, -16.5f))
        .transform()
        .setRotation(Quat(glm::radians(Vec3(0.0f, 180.0f, 0.0f))));
    at(root, kFromGlade, kVillageAt + Vec3(16.5f, 0.1f, 12.0f))
        .transform()
        .setRotation(Quat(glm::radians(Vec3(0.0f, 90.0f, 0.0f))));
    at(root, kFromStrategy, kPathsAt + Vec3(-16.0f, 0.1f, 10.5f));
}

void buildMenu(const Generator& generator, Scene& scene)
{
    auto& root = scene.createRoot<Node>("Menu");
    root.addChild<Camera3D>("Camera");
    // Музыка меню звучит из глубины небольшого зала: источник в 6 м перед
    // камерой (плоский звук в отзвук не идёт), зона отзвука на всю сцену -
    // хвост в полторы секунды и ранние отражения, по которым слышен размер.
    // Громкость - шина Music в настройках.
    auto& stage = root.addChild<Node3D>("Music");
    stage.transform().setPosition({0.0f, 0.0f, -6.0f});
    auto& music = stage.addComponent<AudioSource>();
    music.setClip(generator.sound("Music"));
    music.setLoop(true);
    music.setBus(std::string(kMusicBus));
    music.setVolume(0.6f);
    SpatialSound hall = music.spatialSound();
    hall.minDistance = 3.0f;
    hall.maxDistance = 30.0f;
    hall.airAbsorption = false;
    hall.occlusion = false;
    music.setSpatialSound(hall);
    auto& room = root.addChild<Node3D>("Hall").addComponent<ReverbZone>();
    room.shape.type = ZoneShapeType::Global;
    room.preset.computed = 0.0f;
    room.preset.level = 0.55f;
    room.preset.decay = 1.6f;
    room.preset.damping = 0.45f;
    room.preset.roomSize = 12.0f;
    room.preset.echoLevel = 0.2f;
    room.preset.echoDelay = 0.07f;
    room.preset.echoFeedback = 0.15f;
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
            actions.targetScene = {generator.assets.world};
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

// Мир с одним включённым кварталом area: проверка квартала идёт в
// настоящем мире, но не считает каждый кадр остальные.
void startInArea(Showcase& showcase, const char* area)
{
    REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(kWorldScene)}));
    for (const WorldArea& other : kWorldAreas) {
        Node* node = findInLevel<Node>(showcase, other.name);
        REQUIRE(node);
        node->setActive(std::string_view(other.name) == area);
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
         {"scenes",
          "effects",
          "materials",
          "noise",
          "physics",
          "prefabs",
          "terrain",
          "ui",
          "translations",
          "settings",
          ".build"}) {
        fs::remove_all(kShowcase / folder);
    }
    for (const auto& entry : fs::recursive_directory_iterator(kShowcase)) {
        if (entry.path().extension() == ResourceDatabase::metaExtension()) {
            fs::remove(entry.path());
        }
    }
    for (const char* folder :
         {"scenes", "effects", "materials", "noise", "physics", "prefabs", "terrain", "ui", "translations"}) {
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
    MaterialData lampOff;
    lampOff.values["baseColor"] = {0.35f, 0.3f, 0.22f, 1.0f};
    lampOff.values["roughness"] = {0.2f};
    assets.lampOffMaterial = material("LampOff", lampOff);
    // Светится ярче дневного неба: видно и на солнце.
    MaterialData lampGlow;
    lampGlow.values["baseColor"] = {1.0f, 0.85f, 0.6f, 1.0f};
    lampGlow.values["emission"] = {1.0f, 0.8f, 0.55f};
    lampGlow.values["emissionIntensity"] = {40000.0f};
    assets.lampGlowMaterial = material("LampGlow", lampGlow);
    MaterialData flagCloth;
    flagCloth.values["baseColor"] = {0.75f, 0.12f, 0.1f, 1.0f};
    flagCloth.values["roughness"] = {0.85f};
    flagCloth.cull = MaterialCull::None;
    assets.flagCloth = material("Flag Cloth", flagCloth);
    MaterialData curtainCloth;
    curtainCloth.values["baseColor"] = {0.2f, 0.32f, 0.55f, 1.0f};
    curtainCloth.values["roughness"] = {0.9f};
    curtainCloth.cull = MaterialCull::None;
    assets.curtainCloth = material("Curtain Cloth", curtainCloth);
    MaterialData rope;
    rope.values["baseColor"] = {0.55f, 0.42f, 0.25f, 1.0f};
    rope.values["roughness"] = {0.95f};
    assets.ropeMaterial = material("Rope", rope);
    const auto paint = [&](const char* name, const Vec4& color, float metallic, float roughness) {
        MaterialData data;
        data.values["baseColor"] = {color.r, color.g, color.b, color.a};
        data.values["metallic"] = {metallic};
        data.values["roughness"] = {roughness};

        return material(name, data);
    };
    // Лак кузова гладкий, краска танка матовая, резина шершавая и не металл.
    assets.carPaint = paint("Car Paint", {0.62f, 0.05f, 0.04f, 1.0f}, 0.6f, 0.3f);
    assets.truckPaint = paint("Truck Paint", {0.85f, 0.42f, 0.08f, 1.0f}, 0.5f, 0.4f);
    assets.bikePaint = paint("Bike Paint", {0.08f, 0.08f, 0.09f, 1.0f}, 0.8f, 0.25f);
    assets.tankPaint = paint("Tank Paint", {0.28f, 0.32f, 0.18f, 1.0f}, 0.2f, 0.8f);
    assets.tyre = paint("Tyre", {0.03f, 0.03f, 0.03f, 1.0f}, 0.0f, 0.9f);
    MaterialData swamp;
    swamp.values["baseColor"] = {0.25f, 0.32f, 0.12f, 1.0f};
    swamp.values["roughness"] = {0.9f};
    assets.swampMaterial = material("Swamp", swamp);
    MaterialData zone;
    zone.values["baseColor"] = {0.2f, 0.55f, 1.0f, 1.0f};
    zone.values["emission"] = {0.2f, 0.55f, 1.0f};
    zone.values["emissionIntensity"] = {3000.0f};
    zone.values["roughness"] = {0.6f};
    assets.zoneMaterial = material("Zone", zone);
    MaterialData leather;
    leather.values["baseColor"] = {0.45f, 0.08f, 0.06f, 1.0f};
    leather.values["roughness"] = {0.6f};
    assets.leatherMaterial = material("Leather", leather);
    MaterialData coin;
    coin.values["baseColor"] = {1.0f, 0.78f, 0.3f, 1.0f};
    coin.values["metallic"] = {1.0f};
    coin.values["roughness"] = {0.3f};
    assets.coinMaterial = material("Coin", coin);
    MaterialData carrot;
    carrot.values["baseColor"] = {0.95f, 0.42f, 0.08f, 1.0f};
    carrot.values["roughness"] = {0.7f};
    assets.carrotMaterial = material("Carrot", carrot);
    MaterialData stone;
    stone.values["baseColor"] = {0.42f, 0.41f, 0.39f, 1.0f};
    stone.values["roughness"] = {0.9f};
    assets.stoneMaterial = material("Stone", stone);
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
    // Декали тира: след пули и кольца мишени - свои шейдеры декалей кодом;
    // брызги краски и лужа - встроенный Decal с мягким кругом частиц.
    assets.bulletHoleMaterial = material(
        "BulletHole",
        {.shader = generator.add(fs::path("shaders") / "BulletHole.yshader")}
    );
    assets.targetMaterial = material("Target", {.shader = generator.add(fs::path("shaders") / "TargetRings.yshader")});
    MaterialData splat{.shader = builtin::kDecalShader};
    splat.values["baseColor"] = {0.15f, 0.35f, 1.0f, 0.9f};
    splat.values["roughness"] = {0.25f};
    splat.textures["baseColorMap"] = builtin::kDefaultParticleTexture;
    assets.paintSplatMaterial = material("PaintSplat", splat);
    // Лужа: мокрый пол темнее и гладкий - отражает небо, а клетки под водой
    // видны (цвет меняется наполовину, неровности - нет).
    MaterialData puddle{.shader = builtin::kDecalShader};
    puddle.values["baseColor"] = {0.12f, 0.12f, 0.13f, 1.0f};
    puddle.values["affectsColor"] = {0.5f};
    puddle.values["affectsNormal"] = {0.0f};
    puddle.values["roughness"] = {0.03f};
    puddle.textures["baseColorMap"] = builtin::kDefaultParticleTexture;
    assets.puddleMaterial = material("Puddle", puddle);
    // Небо каждой сцены - свои облака: type 0 - ровные слои, 1 - высокие
    // кучи. На закате солнце у горизонта красит облака со своей стороны
    // рыжим, с другой они тёмно-синие.
    struct SkyLook {
        const char* scene;
        float coverage;
        float type;
        float density;
        float windSpeed;
    };
    constexpr SkyLook kSkies[] = {
        {"World", 0.35f, 0.85f, 1.0f, 8.0f},
        {"Sunset", 0.5f, 0.6f, 1.4f, 12.0f},
        {"Glade", 0.32f, 0.35f, 0.8f, 4.0f},
        {"Strategy", 0.3f, 0.7f, 1.0f, 15.0f},
    };
    for (const SkyLook& look : kSkies) {
        MaterialData sky{.shader = builtin::kPhysicalSkyShader};
        sky.values["cloudCoverage"] = {look.coverage};
        sky.values["cloudType"] = {look.type};
        sky.values["cloudDensity"] = {look.density};
        sky.values["windSpeed"] = {look.windSpeed};
        assets.skies[look.scene] = material(("Sky " + std::string(look.scene)).c_str(), sky);
    }
    for (const auto& [name, color] : std::vector<std::pair<const char*, Vec4>>{
             {"Toon Red", {0.9f, 0.2f, 0.15f, 1.0f}},
             {"Toon Blue", {0.2f, 0.45f, 0.95f, 1.0f}},
             {"Toon Yellow", {0.95f, 0.8f, 0.2f, 1.0f}},
         }) {
        MaterialData toon{.shader = builtin::kToonShader};
        toon.values["baseColor"] = {color.r, color.g, color.b, color.a};
        toon.values["rimIntensity"] = {0.6f};
        assets.toonMaterials.push_back(material(name, toon));
    }

    // Физические материалы.
    const auto physics = [&](const char* name, const PhysicsMaterialData& data) {
        const fs::path file = fs::path("physics") / (std::string(name) + std::string(kPhysicsMaterialFileExtension));
        REQUIRE(writePhysicsMaterialFile(kShowcase / file, data));

        return generator.add(file);
    };
    assets.ice = physics("Ice", {.friction = 0.02f, .frictionCombine = PhysicsCombine::Minimum});
    assets.grass = physics("Grass", {.acoustic = AcousticPreset::Earth});
    assets.wood = physics("Wood", {.acoustic = AcousticPreset::Wood});
    assets.stone = physics("Stone", {.acoustic = AcousticPreset::Stone});
    assets.glass = physics("Glass", {.acoustic = AcousticPreset::Glass});

    // Слои ландшафта мира. Текстуры рисует tools/showcase_assets.py; нормали
    // и маска - данные, а не цвет.
    const auto texture = [&](const std::string& file, const TextureImport& import) {
        const ResourceId id = generator.add(fs::path("textures") / file);
        REQUIRE(generator.project.resources().setImportSettings(id, toJson(import).dump()));

        return id;
    };
    TextureImport linear;
    linear.sampling.colorSpace = ColorSpace::Linear;
    TextureImport normals = linear;
    normals.usage = TextureUsage::NormalMap;
    for (const auto& [name, surface, tiling, triplanar] : std::vector<std::tuple<std::string, ResourceId, float, bool>>{
             {"Grass", assets.grass, 4.0f, false},
             {"Rock", assets.stone, 6.0f, true},
             {"Dirt", 0, 3.0f, false},
             {"Snow", 0, 5.0f, false},
         }) {
        TerrainLayerData layer;
        layer.albedo = {texture(name + " Albedo.png", {})};
        layer.normal = {texture(name + " Normal.png", normals)};
        layer.mask = {texture(name + " Mask.png", linear)};
        layer.tiling = tiling;
        layer.triplanar = triplanar;
        layer.physicsMaterial = {surface};
        const fs::path file = fs::path("terrain") / (name + ".yterrainlayer");
        REQUIRE(writeTerrainLayerFile(kShowcase / file, layer));
        assets.terrainLayers.push_back(generator.add(file));
    }

    // Растительность. У деревьев и куста импостеры: вдали их рисует
    // картинка, запечённая со всех сторон (печёт редактор, тест "Showcase:
    // bake impostors"). Модель читается и раздаёт ID своим мешам и
    // материалам.
    const auto plant = [&](const char* name, bool impostor) {
        const ResourceId id = generator.add(fs::path("models") / (std::string(name) + ".gltf"));
        if (impostor) {
            nlohmann::json import = nlohmann::json::object();
            // Кадр мельче, чем по умолчанию: импостер - только вдали, а
            // файлы лежат в репозитории.
            editor::writeImpostorSetting(import, ImpostorSettings{.frameSize = kShowcaseImpostorFrame});
            REQUIRE(project->resources().setImportSettings(id, import.dump()));
        }
        Scene probe{services};
        probe.createRoot<Node3D>("Probe");
        REQUIRE(probe.instantiate(Ref<Prefab>{id}, *probe.root()));

        return id;
    };
    const auto nested = [&](ResourceId model, std::string_view kind) {
        for (const auto& [key, id] : project->resources().subresources(model)) {
            if (key.starts_with(std::string(kind) + ":")) {
                return id;
            }
        }
        FAIL("no nested " << kind);

        return ResourceId{0};
    };
    const ResourceId pineModel = plant("Pine", true);
    const ResourceId oakModel = plant("Oak", true);
    assets.bush = plant("Bush", true);
    const ResourceId grassModel = plant("Grass", false);
    const ResourceId flowersModel = plant("Flowers", false);
    // Копия материала модели с гибкостью на ветру: так мелочь и деревья
    // качаются в ветре мира.
    const auto swaying = [&](const std::string& name, ResourceId source, float flexibility) {
        const MaterialData* imported = services.resources().get<MaterialData>(source).data;
        REQUIRE(imported);
        MaterialData data = *imported;
        data.values["windFlexibility"] = {flexibility};

        return material(name.c_str(), data);
    };
    assets.grassMesh = nested(grassModel, kinds::kMesh);
    assets.grassMaterial = swaying("Grass Wind", nested(grassModel, kinds::kMaterial), kGrassFlexibility);
    assets.flowersMesh = nested(flowersModel, kinds::kMesh);
    assets.flowersMaterial = swaying("Flowers Wind", nested(flowersModel, kinds::kMaterial), kFlowersFlexibility);

    // Звуки делает tools/generate_showcase_sounds.py; здесь только ID.
    for (const auto& entry : fs::directory_iterator(kShowcase / "sounds")) {
        if (entry.path().extension() == ".wav") {
            assets.sounds[entry.path().stem().string()] = generator.add(fs::path("sounds") / entry.path().filename());
        }
    }
    // Под водой скрипт включает фильтры шин: в проекте они есть, но выключены.
    std::vector<AudioBus> buses = defaultAudioBuses();
    for (AudioBus& bus : buses) {
        if (bus.name == kEffectsBus || bus.name == kMusicBus) {
            bus.effects.push_back({.type = AudioEffectType::LowPass, .enabled = false});
        }
    }
    project->settings().get<AudioSettings>().setBuses(buses);
    assets.bouncy = physics("Bouncy", {.restitution = 0.9f, .restitutionCombine = PhysicsCombine::Maximum});

    // Эффекты.
    const auto effect = [&](const char* name, const ParticleEffectData& data) {
        const fs::path file = fs::path("effects") / (std::string(name) + std::string(kParticleEffectFileExtension));
        REQUIRE(writeParticleEffectFile(kShowcase / file, data));

        return generator.add(file);
    };
    assets.flames = effect("Flames", flames(assets.flameMaterial));
    assets.smoke = effect("Smoke", smoke(kSmokeWindInfluence));
    assets.stillSmoke = effect("Still Smoke", smoke(0.0f));
    assets.embers = effect("Embers", embers());
    assets.portalSparks = effect("PortalSparks", portalSparks());
    assets.punchImpact = effect("PunchImpact", punchImpact());
    assets.splash = effect("Splash", splash());
    assets.rain = effect("Rain", rain(assets.splash));
    assets.paintBalls = effect("PaintBalls", paintBalls(assets.paintSplatMaterial));
    assets.wireSparks = effect("WireSparks", wireSparks());

    // Шумы уголка "Ветер": общий шум облаков и текстуры столбов - из него и
    // из своих шумов.
    const fs::path cloudsFile = fs::path("noise") / (std::string("Clouds") + std::string(kNoiseFileExtension));
    REQUIRE(writeNoiseFile(
        kShowcase / cloudsFile,
        {.kind = NoiseKind::Perlin, .seed = 5, .frequency = 0.02f, .fractal = NoiseFractal::FBm, .octaves = 5}
    ));
    const ResourceId clouds = generator.add(cloudsFile);
    const auto noiseTexture = [&](const char* name, const NoiseTextureSettings& settings) {
        const fs::path file = fs::path("noise") / (std::string(name) + std::string(kNoiseTextureFileExtension));
        REQUIRE(writeNoiseTextureFile(kShowcase / file, settings));

        return generator.add(file);
    };
    MaterialData cloudsLook;
    cloudsLook.values["baseColor"] = {0.75f, 0.85f, 1.0f, 1.0f};
    cloudsLook.textures["baseColorMap"] = noiseTexture(
        "Clouds",
        {.noise = {clouds}, .seamless = true, .colorSpace = ColorSpace::Srgb}
    );
    assets.noiseCloudsMaterial = material("Noise Clouds", cloudsLook);
    MaterialData stonesLook;
    stonesLook.values["baseColor"] = {0.55f, 0.52f, 0.48f, 1.0f};
    stonesLook.values["roughness"] = {0.85f};
    stonesLook.textures["normalMap"] = noiseTexture(
        "Stones",
        {.settings = {.kind = NoiseKind::Cellular, .frequency = 0.03f, .cellularReturn = CellularReturn::Distance2Sub},
         .seamless = true,
         .mapType = NoiseTextureMap::NormalMap,
         .bumpStrength = 6.0f}
    );
    assets.noiseStonesMaterial = material("Noise Stones", stonesLook);
    MaterialData ridgesLook;
    ridgesLook.values["baseColor"] = {1.0f, 0.75f, 0.45f, 1.0f};
    ridgesLook.textures["baseColorMap"] = noiseTexture(
        "Ridges",
        {.settings =
             {.kind = NoiseKind::Perlin, .seed = 9, .frequency = 0.015f, .fractal = NoiseFractal::Ridged, .octaves = 4},
         .seamless = true,
         .colorSpace = ColorSpace::Srgb}
    );
    assets.noiseRidgesMaterial = material("Noise Ridges", ridgesLook);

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

    // Манекен: прыжок не повторяется; анимации модели - вложенные ресурсы с ID.
    assets.dummy = generator.add(kDummyModel);
    REQUIRE(project->resources().setImportSettings(assets.dummy, R"({"animationLoops":{"Jump":"None"}})"));
    {
        Scene probe{services};
        probe.createRoot<Node3D>("Probe");
        REQUIRE(probe.instantiate(Ref<Prefab>{assets.dummy}, *probe.root()));
    }
    for (const auto& [key, id] : project->resources().subresources(assets.dummy)) {
        if (key.starts_with("animation:")) {
            assets.dummyAnimations[std::string(subresourceName(key))] = id;
        }
    }
    REQUIRE(assets.dummyAnimations.size() == 10);
    // Руки: удары не повторяются, стойка - по кругу.
    assets.arms = generator.add(kArmsModel);
    REQUIRE(project->resources().setImportSettings(assets.arms, R"({"animationLoops":{"Jab":"None","Cross":"None"}})"));
    {
        Scene probe{services};
        probe.createRoot<Node3D>("Probe");
        REQUIRE(probe.instantiate(Ref<Prefab>{assets.arms}, *probe.root()));
    }
    for (const auto& [key, id] : project->resources().subresources(assets.arms)) {
        if (key.starts_with("animation:")) {
            assets.armsAnimations[std::string(subresourceName(key))] = id;
        }
    }
    REQUIRE(assets.armsAnimations.size() == 3);
    const auto animation = [&](const char* name, const AnimationData& data) {
        const fs::path file = fs::path("animations") / (std::string(name) + std::string(kAnimationFileExtension));
        fs::create_directories(kShowcase / file.parent_path());
        REQUIRE(writeAnimationFile(kShowcase / file, data));

        return generator.add(file);
    };
    assets.doorSwing = animation("DoorSwing", doorSwing());
    assets.liftRide = animation("LiftRide", liftRide());
    assets.lampFlicker = animation("LampFlicker", lampFlicker());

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
        // Ящик лёгкий (1 кг): его удары слабее, чем у тяжёлого по умолчанию.
        auto& impact = root.addComponent<ImpactSound>();
        impact.setClips({generator.sound("BoxImpact1"), generator.sound("BoxImpact2")});
        impact.setMinImpulse(0.4f);
        impact.setFullImpulse(8.0f);
        generator.script(root, "Carriable");
        const fs::path file = fs::path("prefabs") / (std::string("Crate") + std::string(kPrefabFileExtension));
        REQUIRE(serializer.save(prefab, kShowcase / file));
        assets.crate = generator.add(file);
    }
    const auto savePrefab = [&](const char* name, const std::function<void(Node3D&)>& fill) {
        Scene prefab{services};
        fill(prefab.createRoot<Node3D>(name));
        const fs::path file = fs::path("prefabs") / (std::string(name) + std::string(kPrefabFileExtension));
        REQUIRE(serializer.save(prefab, kShowcase / file));

        return generator.add(file);
    };
    assets.portal = savePrefab("Portal", [&](Node3D& root) {
        buildPortal(generator, root);
    });
    assets.coin = savePrefab("Coin", [&](Node3D& root) {
        buildCoin(generator, root);
    });
    // Мяч: размер у модели, коллайдер того же радиуса, отскок - от материала.
    assets.ball = savePrefab("Ball", [&](Node3D& root) {
        constexpr float kBallRadius = 0.3f;
        root.addComponent<RigidBody>().setMass(0.5f);
        auto& collider = root.addComponent<SphereCollider>();
        collider.setRadius(kBallRadius);
        collider.setMaterial({assets.bouncy});
        meshNode(root, "Model", builtin::kSphereMesh, builtin::kBlockoutRedMaterial, Vec3(0.0f))
            .transform()
            .setScale(Vec3(2.0f * kBallRadius));
    });
    // Столб забора рельсов: цилиндр блокаута.
    assets.post = savePrefab("Post", [&](Node3D& root) {
        root.addComponent<MeshRenderer>().setMaterials({{builtin::kBlockoutDarkMaterial}});
        auto& shape = root.addComponent<BlockoutShape>();
        shape.setKind(BlockoutKind::Cylinder);
        shape.setRadius(0.08f);
        shape.setHeight(1.2f);
    });
    // Деревья: модель и ствол-капсула, в который не пройти; крона без
    // коллайдера.
    const auto tree = [&](const char* name, ResourceId model, float radius, float height) {
        return savePrefab(name, [&](Node3D& root) {
            REQUIRE(root.scene()->instantiate(Ref<Prefab>{model}, root));
            // Материалы модели - копиями с гибкостью дерева: крона качается.
            std::map<ResourceId, ResourceRef> copies;
            forEachInBranch(root, [&](Node& node) {
                auto* renderer = node.getComponent<MeshRenderer>();
                if (!renderer) {
                    return;
                }
                std::vector<ResourceRef> materials = renderer->materials();
                for (ResourceRef& slot : materials) {
                    if (slot.id == 0) {
                        continue;
                    }
                    if (!copies.contains(slot.id)) {
                        const std::string copy = std::string(name) + " Wind " + std::to_string(copies.size() + 1);
                        copies[slot.id] = {swaying(copy, slot.id, kTreeFlexibility)};
                    }
                    slot = copies[slot.id];
                }
                renderer->setMaterials(std::move(materials));
            });
            auto& trunk = root.addComponent<CapsuleCollider>();
            trunk.setRadius(radius);
            trunk.setHeight(height);
            trunk.setCenter({0.0f, height * 0.5f, 0.0f});
            trunk.setMaterial({assets.wood});
        });
    };
    assets.pine = tree("Pine", pineModel, 0.3f, 9.0f);
    assets.oak = tree("Oak", oakModel, 0.45f, 4.5f);
    // Переход между сценами: глобальный узел, живёт всю игру.
    assets.travel = savePrefab("Travel", [&](Node3D& root) {
        generator.script(root, "Travel");
    });
    // Камень пещеры: цилиндр блокаута, размер - у экземпляра.
    assets.rock = savePrefab("Rock", [&](Node3D& root) {
        root.addComponent<MeshRenderer>().setMaterials({{builtin::kBlockoutGreyMaterial}});
        root.addComponent<BlockoutShape>().setKind(BlockoutKind::Cylinder);
        root.addComponent<MeshCollider>().setSource(MeshSource::Renderer);
    });

    // Сцены ссылаются друг на друга: сначала пустые файлы ради ID.
    for (const char* file : {kMenuScene, kWorldScene, kSunsetScene, kGladeScene, kStrategyScene}) {
        Scene empty{services};
        empty.createRoot<Node>("Empty");
        REQUIRE(serializer.save(empty, kShowcase / file));
    }
    assets.menu = generator.add(kMenuScene);
    assets.world = generator.add(kWorldScene);
    assets.sunset = generator.add(kSunsetScene);
    assets.glade = generator.add(kGladeScene);
    assets.strategy = generator.add(kStrategyScene);
    writePauseMenu(generator);

    auto& ai = project->settings().get<AiSettings>();
    ai.factions = {kPlayerFaction, kFighterFaction, kGuardFaction, kFollowerFaction, kFoodFaction};
    ai.setAttitude(kPlayerFaction, kFighterFaction, Attitude::Hostile);
    ai.setAttitude(kPlayerFaction, kGuardFaction, Attitude::Hostile);
    ai.setAttitude(kFollowerFaction, kFoodFaction, Attitude::Friendly);
    // Области навигации - до сцен: их карты печёт генератор.
    project->settings().get<NavigationSettings>().setAreas(
        {{.name = kSwampArea, .cost = kSwampCost, .color = {0.55f, 0.75f, 0.2f, 1.0f}}}
    );
    const auto build = [&](const char* file, void (*make)(const Generator&, Scene&)) {
        Scene scene{services};
        make(generator, scene);
        if (std::string_view(file) == kWorldScene) {
            for (const WorldArea& area : kWorldAreas) {
                Node* branch = scene.root()->find(area.name);
                REQUIRE(branch);
                addBouncedLight(*branch);
            }
        } else if (std::string_view(file) != kMenuScene) {
            addBouncedLight(*scene.root());
        }
        if (std::string_view(file) != kMenuScene) {
            softShadows(*scene.root());
        }
        REQUIRE(serializer.save(scene, kShowcase / file));
    };
    build(kWorldScene, buildWorld);
    build(kSunsetScene, buildSunset);
    build(kGladeScene, buildGlade);
    build(kStrategyScene, buildStrategy);
    build(kMenuScene, buildMenu);

    auto& general = project->settings().get<GeneralSettings>();
    general.gameName = "Yqlora Showcase";
    general.startupScene = {assets.menu};
    general.translations = translations;
    general.globalNodes = {{assets.travel}};
    auto& buildSettings = project->settings().get<BuildSettings>();
    buildSettings.scenes = {{assets.world}, {assets.sunset}, {assets.glade}, {assets.strategy}};
    REQUIRE(project->settings().save(general));
    REQUIRE(project->settings().save(project->settings().get<AudioSettings>()));
    REQUIRE(project->settings().save(buildSettings));
    auto& layers = project->settings().get<LayerSettings>();
    std::vector<std::string> names = layers.names();
    names[kPlayerBodyLayer] = "PlayerBody";
    names[kArmsLayer] = "FirstPersonArms";
    layers.setNames(names);
    REQUIRE(project->settings().save(layers));
    REQUIRE(project->settings().save(project->settings().get<NavigationSettings>()));
    REQUIRE(project->settings().save(ai));
    REQUIRE(project->save());
    services.setProject(nullptr);
}

TEST_CASE("Showcase: Play in the menu opens the world, its portals the rainy sunset and the glade, and back to them")
{
    Showcase showcase;
    REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(kMenuScene)}));
    showcase.run(0.1f);
    auto* play = findInLevel<Button>(showcase, "Canvas/Center/Column/Play");
    REQUIRE(play);
    play->onPressed.emit();
    REQUIRE(waitForLevel(showcase, "World"));

    // Портал: игрок входит в его ворота - затемнение и загрузка.
    const auto walkInto = [&](const char* gate) {
        auto* player = findInLevel<Node3D>(showcase, "Player");
        auto* target = findInLevel<Node3D>(showcase, gate);
        REQUIRE(player);
        REQUIRE(target);
        player->setWorldPosition(target->worldPosition() + Vec3(0.0f, 0.1f, 0.0f));
    };
    // Вернувшись, игрок стоит у портала, через который ушёл, а не в начале мира.
    const auto standsAt = [&](const char* arrival) {
        auto* player = findInLevel<Node3D>(showcase, "Player");
        auto* point = findInLevel<Node3D>(showcase, arrival);
        REQUIRE(player);
        REQUIRE(point);
        CHECK(glm::length(player->worldPosition() - point->worldPosition()) < 1.0f);
    };
    showcase.run(0.5f);
    walkInto("Village/Portal/Gate");
    REQUIRE(waitForLevel(showcase, "Sunset"));
    showcase.run(0.5f);
    walkInto("Portal/Gate");
    REQUIRE(waitForLevel(showcase, "World"));
    showcase.run(0.1f);
    standsAt(kFromSunset);
    showcase.run(0.5f);
    walkInto("Village/Glade Door/Portal/Gate");
    REQUIRE(waitForLevel(showcase, "Glade"));
    showcase.run(0.5f);
    walkInto("Portal/Gate");
    REQUIRE(waitForLevel(showcase, "World"));
    showcase.run(0.1f);
    standsAt(kFromGlade);
}

TEST_CASE("Showcase: in the village the player stands, coins are picked, the fire burns, lava hurts")
{
    Showcase showcase;
    startInArea(showcase, "Village");
    auto* platform = findInLevel<Node3D>(showcase, "Village/Platform");
    REQUIRE(platform);
    const Vec3 platformStart = platform->worldPosition();
    showcase.run(2.0f);

    auto* player = findInLevel<Node3D>(showcase, "Player");
    REQUIRE(player);
    CHECK(player->worldPosition().y > -0.2f);
    CHECK(player->worldPosition().y < 0.5f);
    auto* crate = findInLevel<Node3D>(showcase, "Village/Crate 4");
    REQUIRE(crate);
    CHECK(crate->worldPosition().y > 0.3f);
    for (const char* emitter :
         {"Village/Campfire/Flames", "Village/Campfire/Smoke", "Village/Campfire/Embers", "Village/Portal/Swirl"}) {
        CAPTURE(emitter);
        auto* fire = findInLevel<ParticleEmitter>(showcase, emitter);
        REQUIRE(fire);
        CHECK(fire->particleCount() > 0);
    }
    showcase.run(1.0f);
    CHECK(glm::length(platform->worldPosition() - platformStart) > 0.5f);

    auto* coin = findInLevel<Node3D>(showcase, "Village/Coin 1");
    REQUIRE(coin);
    player->setWorldPosition(coin->worldPosition() - Vec3(0.0f, 1.0f, 0.0f));
    showcase.run(0.3f);
    CHECK(findInLevel<Node3D>(showcase, "Village/Coin 1") == nullptr);
    auto* coins = findInLevel<Label>(showcase, "HUD/Coins");
    REQUIRE(coins);
    CHECK(coins->text().find('1') != std::string::npos);

    auto* health = player->getComponent<Health>();
    auto* lava = findInLevel<Node3D>(showcase, "Village/Lava");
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
    startInArea(showcase, "Village");
    showcase.run(0.5f);
    auto* player = findInLevel<Node3D>(showcase, "Player");
    auto* first = findInLevel<FirstPersonCamera>(showcase, "Player/First Person Rig");
    auto* third = findInLevel<ThirdPersonCamera>(showcase, "Third Person Rig");
    auto* top = findInLevel<FollowCamera>(showcase, "Top Down Rig");
    auto* hut = findInLevel<Node3D>(showcase, "Village/Hut");
    auto* yard = findInLevel<Node3D>(showcase, "Village/Yard");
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
    player->setWorldPosition(kVillageAt + Vec3(0.0f, 0.1f, 6.0f));
    showcase.run(0.3f);
    CHECK(third->priority() > top->priority());
}

TEST_CASE("Showcase: the workshop's rope hangs, the spring holds, the balls bounce, the ice crate slides")
{
    Showcase showcase;
    startInArea(showcase, "Workshop");
    auto* ball = findInLevel<Node3D>(showcase, "Workshop/Ball 3");
    auto* sled = findInLevel<Node3D>(showcase, "Workshop/Ice Crate");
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

    auto* lantern = findInLevel<Node3D>(showcase, "Workshop/Lantern");
    REQUIRE(lantern);
    CHECK(lantern->worldPosition().y > 0.5f);
    CHECK(lantern->worldPosition().y < 4.5f);
    auto* weight = findInLevel<Node3D>(showcase, "Workshop/Spring Crate");
    REQUIRE(weight);
    CHECK(weight->worldPosition().y > 2.5f);
}

TEST_CASE("Showcase: in the boxing ring the arms show in first person, punches swing the bag")
{
    Showcase showcase;
    startInArea(showcase, "Workshop");
    showcase.run(0.5f);
    auto* player = findInLevel<Node3D>(showcase, "Player");
    auto* camera = findInLevel<Camera3D>(showcase, "Camera");
    auto* arms = findInLevel<Camera3D>(showcase, "Camera/Arms Camera");
    auto* first = findInLevel<FirstPersonCamera>(showcase, "Player/First Person Rig");
    auto* bag = findInLevel<RigidBody>(showcase, "Workshop/Boxing Ring/Heavy Bag");
    auto* zone = findInLevel<Node>(showcase, "Workshop/Boxing Ring/Ring Zone");
    REQUIRE(player);
    REQUIRE(camera);
    REQUIRE(arms);
    REQUIRE(first);
    REQUIRE(bag);
    REQUIRE(zone);
    Component* boxer = nullptr;
    for (const auto& component : zone->components()) {
        if (component->typeName() == "Boxer") {
            boxer = component.get();
        }
    }
    REQUIRE(boxer);
    // Вне ринга рук нет, тело видно, а руки главная камера не рисует никогда.
    CHECK_FALSE(arms->active());
    CHECK(inMask(camera->cullingMask(), kPlayerBodyLayer));
    CHECK_FALSE(inMask(camera->cullingMask(), kArmsLayer));

    // На ринге, лицом к груше (она к -Z от середины).
    auto* ring = findInLevel<Node3D>(showcase, "Workshop/Boxing Ring");
    REQUIRE(ring);
    player->setWorldPosition(ring->worldPosition() + Vec3(0.0f, 0.3f, -0.1f));
    // Камера переходит с вида сзади на вид от первого лица плавно.
    showcase.run(2.0f);
    CHECK(first->inputEnabled());
    CHECK(arms->active());
    CHECK_FALSE(inMask(camera->cullingMask(), kPlayerBodyLayer));

    // Прямой левой, потом правой: груша качается от каждого.
    auto* bagNode = findInLevel<Node3D>(showcase, "Workshop/Boxing Ring/Heavy Bag");
    REQUIRE(bagNode);
    const Vec3 rest = bagNode->worldPosition();
    CHECK(callMethod(*boxer, "punchLeft", {}, showcase.registry).called);
    showcase.run(0.3f);
    CHECK(glm::length(bag->velocity()) > 0.2f);
    showcase.run(0.4f);
    CHECK(callMethod(*boxer, "punchRight", {}, showcase.registry).called);
    showcase.run(0.3f);
    CHECK(glm::length(bagNode->worldPosition() - rest) > 0.05f);

    // Ушёл с ринга - снова вид сзади, тело видно, рук нет.
    player->setWorldPosition(ring->worldPosition() + Vec3(5.0f, 0.1f, 0.0f));
    showcase.run(0.5f);
    CHECK_FALSE(arms->active());
    CHECK(inMask(camera->cullingMask(), kPlayerBodyLayer));
}

TEST_CASE(
    "Showcase: the fighter of the second ring comes at the player and punches, falls from the last punch and comes back"
)
{
    Showcase showcase;
    startInArea(showcase, "Workshop");
    showcase.run(0.5f);
    auto* player = findInLevel<Node3D>(showcase, "Player");
    auto* ring = findInLevel<Node3D>(showcase, "Workshop/Fighter Ring");
    auto* fighter = findInLevel<Node3D>(showcase, "Workshop/Fighter Ring/Fighter");
    auto* zone = findInLevel<Node>(showcase, "Workshop/Fighter Ring/Ring Zone");
    REQUIRE(player);
    REQUIRE(ring);
    REQUIRE(fighter);
    REQUIRE(zone);
    auto* playerHealth = player->getComponent<Health>();
    auto* fighterHealth = fighter->getComponent<Health>();
    auto* ragdoll = fighter->getComponent<Ragdoll>();
    REQUIRE(playerHealth);
    REQUIRE(fighterHealth);
    REQUIRE(ragdoll);

    // Игрок вне ринга: боец стоит в середине.
    const Vec3 start = fighter->worldPosition();
    showcase.run(1.5f);
    CHECK(glm::length(fighter->worldPosition() - start) < 1.2f);

    // Игрок на ринге: боец подходит и бьёт.
    player->setWorldPosition(ring->worldPosition() + Vec3(1.6f, 0.3f, 1.2f));
    showcase.run(5.0f);
    CHECK(glm::length(fighter->worldPosition() - player->worldPosition()) < 1.8f);
    CHECK(playerHealth->health() < playerHealth->maxHealth());
    // С помоста боец не сходит.
    const Vec3 offset = fighter->worldPosition() - ring->worldPosition();
    CHECK(std::abs(offset.x) < kRingHalf);
    CHECK(std::abs(offset.z) < kRingHalf);

    // Удар игрока в перчатках по бойцу отнимает здоровье.
    Component* boxer = nullptr;
    for (const auto& component : zone->components()) {
        if (component->typeName() == "Boxer") {
            boxer = component.get();
        }
    }
    REQUIRE(boxer);
    auto* first = findInLevel<FirstPersonCamera>(showcase, "Player/First Person Rig");
    REQUIRE(first);
    const float before = fighterHealth->health();
    for (int attempt = 0; attempt < 6 && fighterHealth->health() == before; ++attempt) {
        // Шаг к бойцу на расстояние удара, лицом к нему.
        Vec3 towards = fighter->worldPosition() - player->worldPosition();
        towards.y = 0.0f;
        player->setWorldPosition(fighter->worldPosition() - glm::normalize(towards) * 0.8f + Vec3(0.0f, 0.1f, 0.0f));
        // Игрок смотрит на бойца: поворот камеры от первого лица.
        first->setYawPitch(yawDegreesOf(towards), 0.0f);
        showcase.run(0.2f);
        callMethod(*boxer, attempt % 2 == 0 ? "punchLeft" : "punchRight", {}, showcase.registry);
        showcase.run(0.5f);
    }
    CHECK(fighterHealth->health() < before);
    // Попадание - анимация верха тела и полшага назад, тело не разваливается.
    CHECK(fighter->getComponent<Ragdoll>()->mode() == RagdollMode::Animated);
    // В точке удара вспыхнули частицы: эмиттер вспышки перенесён к бойцу.
    auto* sparks = findInLevel<Node3D>(showcase, "Workshop/Punch Sparks");
    REQUIRE(sparks);
    CHECK(glm::length(sparks->worldPosition() - fighter->worldPosition()) < 2.5f);

    // Последний удар: обмяк рэгдоллом и отлетел; через несколько секунд снова в строю.
    fighterHealth->damage(fighterHealth->health() - 1.0f, {player->id()});
    showcase.run(0.4f);
    fighterHealth->damage(10.0f, {player->id()});
    showcase.run(0.1f);
    CHECK(fighterHealth->isDead());
    CHECK(ragdoll->mode() == RagdollMode::Limp);
    showcase.run(5.0f);
    CHECK_FALSE(fighterHealth->isDead());
    CHECK(ragdoll->mode() == RagdollMode::Animated);
    CHECK(fighterHealth->health() == fighterHealth->maxHealth());
}

namespace {

Component* scriptComponent(Node& node, std::string_view type)
{
    for (const auto& component : node.components()) {
        if (component->typeName() == type) {
            return component.get();
        }
    }

    return nullptr;
}

} // namespace

TEST_CASE(
    "Showcase: in the AI yard a guard patrols, sees a standing player but not one crouching behind a crate, hears a "
    "stone"
)
{
    Showcase showcase;
    startInArea(showcase, "AI Yard");
    showcase.run(0.5f);
    auto* player = findInLevel<Node3D>(showcase, "Player");
    auto* guard = findInLevel<Node3D>(showcase, "AI Yard/Guard 1");
    REQUIRE(player);
    REQUIRE(guard);
    auto* agent = guard->getComponent<BehaviorAgent>();
    auto* eyes = guard->getComponent<Perception>();
    REQUIRE(agent);
    REQUIRE(eyes);

    // Обход: стражник уходит от первого поста. У поста он ждёт 1.5 с и ещё
    // до 1 с наугад, поэтому проверяется не место в одну минуту, а самое
    // дальнее за промежуток с запасом на ожидание.
    const Vec3 start = guard->worldPosition();
    constexpr float kPatrolWindow = 6.0f;
    constexpr float kPatrolStep = 0.25f;
    float farthest = 0.0f;
    for (float time = 0.0f; time < kPatrolWindow; time += kPatrolStep) {
        showcase.run(kPatrolStep);
        farthest = std::max(farthest, glm::length(guard->worldPosition() - start));
    }
    CHECK(farthest > 2.0f);

    // Стражник стоит у ящика лицом на север; игрок за ящиком.
    agent->setPaused(true);
    guard->getComponent<NavigationAgent>()->stop();
    guard->setWorldPosition(kAiYardAt + Vec3(-1.0f, 0.1f, -5.0f));
    guard->transform().setRotation(Quat(1.0f, 0.0f, 0.0f, 0.0f));
    player->setWorldPosition(kAiYardAt + Vec3(-1.0f, 0.1f, -10.3f));
    auto* walker = player->getComponent<PlayerController>();
    REQUIRE(walker);
    // Присед из кода: ввод игрока его не сбросит.
    walker->setInputEnabled(false);
    walker->setCrouching(true);
    showcase.run(2.0f);
    CHECK_FALSE(eyes->canSee({player->id()}));
    walker->setCrouching(false);
    showcase.run(2.0f);
    CHECK(eyes->canSee({player->id()}));

    // Заметил - бежит и бьёт.
    agent->setPaused(false);
    auto* health = player->getComponent<Health>();
    REQUIRE(health);
    showcase.run(5.0f);
    CHECK(health->health() < health->maxHealth());

    // Камень, упавший рядом, слышно: ключ heard у стражника.
    player->setWorldPosition(kAiYardAt + Vec3(0.0f, 0.1f, 15.0f));
    showcase.run(1.0f);
    auto* stone = findInLevel<Node3D>(showcase, "AI Yard/Stone 1");
    REQUIRE(stone);
    stone->setWorldPosition(guard->worldPosition() + Vec3(3.0f, 3.0f, 0.0f));
    showcase.run(1.5f);
    CHECK(agent->blackboard().value<Vec3>("heard") != Vec3(0.0f));
}

TEST_CASE("Showcase: in the AI yard the player punches a guard down in third person, the guard comes back")
{
    Showcase showcase;
    startInArea(showcase, "AI Yard");
    showcase.run(0.5f);
    auto* player = findInLevel<Node3D>(showcase, "Player");
    auto* guard = findInLevel<Node3D>(showcase, "AI Yard/Guard 2");
    REQUIRE(player);
    REQUIRE(guard);
    guard->getComponent<BehaviorAgent>()->setPaused(true);
    guard->getComponent<NavigationAgent>()->stop();
    guard->setWorldPosition(kAiYardAt + Vec3(-10.0f, 0.1f, 8.0f));
    player->setWorldPosition(kAiYardAt + Vec3(-10.0f, 0.1f, 9.0f));
    player->transform().setRotation(Quat(1.0f, 0.0f, 0.0f, 0.0f));
    showcase.run(0.5f);
    Component* punch = scriptComponent(*player, "PlayerPunch");
    REQUIRE(punch);
    auto* health = guard->getComponent<Health>();
    auto* ragdoll = guard->getComponent<Ragdoll>();
    REQUIRE(health);
    REQUIRE(ragdoll);
    CHECK(callMethod(*punch, "punchNow", {}, showcase.registry).called);
    showcase.run(0.5f);
    CHECK(health->health() < health->maxHealth());
    for (int i = 0; i < 6 && !health->isDead(); ++i) {
        player->setWorldPosition(guard->worldPosition() + Vec3(0.0f, 0.0f, 1.0f));
        player->transform().setRotation(Quat(1.0f, 0.0f, 0.0f, 0.0f));
        callMethod(*punch, "punchNow", {}, showcase.registry);
        showcase.run(0.6f);
    }
    CHECK(health->isDead());
    CHECK(ragdoll->mode() == RagdollMode::Limp);
    showcase.run(6.0f);
    CHECK_FALSE(health->isDead());
    CHECK(ragdoll->mode() == RagdollMode::Animated);
}

TEST_CASE("Showcase: in the AI yard the dummies follow the carrot in the player's hands, not the one lying")
{
    Showcase showcase;
    startInArea(showcase, "AI Yard");
    showcase.run(0.5f);
    auto* player = findInLevel<Node3D>(showcase, "Player");
    auto* carrot = findInLevel<Node3D>(showcase, "AI Yard/Carrot");
    REQUIRE(player);
    REQUIRE(carrot);
    std::vector<Node3D*> followers;
    for (int i = 1; i <= 4; ++i) {
        auto* follower = findInLevel<Node3D>(showcase, "AI Yard/Follower " + std::to_string(i));
        REQUIRE(follower);
        followers.push_back(follower);
    }
    // Лежащая морковка никому не интересна.
    showcase.run(2.0f);
    for (Node3D* follower : followers) {
        CHECK(follower->getComponent<BehaviorAgent>()->blackboard().value<NodeRef>("carrot") == NodeRef{});
    }

    // В руках: манекены видят её и подходят.
    player->setWorldPosition(carrot->worldPosition() + Vec3(0.0f, 0.0f, 1.0f));
    showcase.run(0.3f);
    Component* carrier = scriptComponent(*player, "Carrier");
    REQUIRE(carrier);
    const std::array<PropertyValue, 1> carrotArgument{PropertyValue{NodeRef{carrot->id()}}};
    REQUIRE(callMethod(*carrier, "toggle", carrotArgument, showcase.registry).called);
    showcase.run(12.0f);
    int near = 0;
    for (Node3D* follower : followers) {
        if (glm::length(follower->worldPosition() - player->worldPosition()) < 3.5f) {
            ++near;
        }
    }
    CHECK(near >= 3);

    // Положил - интерес пропал.
    REQUIRE(callMethod(*carrier, "toggle", carrotArgument, showcase.registry).called);
    showcase.run(1.0f);
    for (Node3D* follower : followers) {
        CHECK(follower->getComponent<BehaviorAgent>()->blackboard().value<NodeRef>("carrot") == NodeRef{});
    }
}

TEST_CASE("Showcase: a crate is carried and thrown, the lever lifts the gate, the bridge hangs, the snake crawls")
{
    Showcase showcase;
    startInArea(showcase, "Workshop");
    showcase.run(1.0f);
    auto* player = findInLevel<Node3D>(showcase, "Player");
    auto* crate = findInLevel<Node3D>(showcase, "Workshop/Crate 2");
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

    auto* lever = findInLevel<Interactable>(showcase, "Workshop/Lever");
    auto* portcullis = findInLevel<Node3D>(showcase, "Workshop/Portcullis");
    REQUIRE(lever);
    REQUIRE(portcullis);
    const float closed = portcullis->worldPosition().y;
    lever->onInteract.emit(NodeRef{player->id()});
    showcase.run(2.0f);
    CHECK(portcullis->worldPosition().y > closed + 1.5f);

    // Мост провисает, но держится за столбы.
    auto* bridge = findInLevel<Node3D>(showcase, "Workshop/Chain Bridge");
    REQUIRE(bridge);
    REQUIRE(!bridge->children().empty());
    const auto* middle = dynamic_cast<const Node3D*>(bridge->children()[bridge->children().size() / 2].get());
    REQUIRE(middle);
    CHECK(middle->worldPosition().y < 2.45f);
    CHECK(middle->worldPosition().y > 0.5f);

    auto* snake = findInLevel<Node3D>(showcase, "Workshop/Snake");
    auto* tower = findInLevel<Node3D>(showcase, "Workshop/Glued Crate 3");
    REQUIRE(snake);
    REQUIRE(tower);
    const Vec3 snakeStart = snake->worldPosition();
    showcase.run(3.0f);
    CHECK(glm::length(snake->worldPosition() - snakeStart) > 0.2f);
    CHECK(tower->worldPosition().y > 2.3f);
}

TEST_CASE("Showcase: rain at the sunset hits the floor and splashes, and it is heard")
{
    Showcase showcase;
    REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(kSunsetScene)}));
    showcase.run(3.0f);
    auto* rain = findInLevel<ParticleEmitter>(showcase, "Rain");
    REQUIRE(rain);
    CHECK(rain->particleCount() > 100);
    std::size_t splashes = 0;
    for (const auto& sub : rain->subParticles()) {
        splashes += sub.simulation->particles().size();
    }
    CHECK(splashes > 0);
    CHECK(findInLevel<AmbientZone>(showcase, "Rain Sound") != nullptr);
}

TEST_CASE("Showcase: the sound glade sounds, a crate hits loud, the pool muffles the buses, the cave is baked")
{
    Showcase showcase;
    showcase.services.audio().start();
    REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(kGladeScene)}));
    showcase.run(1.0f);
    AudioWorld* world = showcase.game.system<AudioWorld>();
    REQUIRE(world);
    CHECK(world->audible());
    auto* bell = findInLevel<AudioSource>(showcase, "Cave/Bell");
    REQUIRE(bell);
    CHECK(bell->isPlaying());
    CHECK(world->ambientVolume(*findInLevel<AmbientZone>(showcase, "Forest/Wind")) > 0.0f);

    // Ящик с высоты бьёт о землю громко, а лежащие молчат.
    auto* crate = findInLevel<Node3D>(showcase, "Crate 1");
    REQUIRE(crate);
    auto* impact = crate->getComponent<ImpactSound>();
    REQUIRE(impact);
    CHECK(impact->lastClip().id == 0);
    crate->setWorldPosition({-9.0f, 6.0f, 12.0f});
    // Первый удар о землю; кувыркаясь дальше, ящик стучит уже тише.
    for (int i = 0; i < 2 * kFramesPerSecond && impact->lastClip().id == 0; ++i) {
        showcase.run(kFrame);
    }
    CHECK(impact->lastClip().id != 0);
    CHECK(impact->lastVolume() > 0.5f);

    // У дна бассейна у шин включается их фильтр.
    auto* player = findInLevel<Node3D>(showcase, "Player");
    REQUIRE(player);
    CHECK_FALSE(world->busEffect(kEffectsBus, 0)->enabled);
    player->setWorldPosition({16.0f, -2.4f, -22.0f});
    showcase.run(0.5f);
    CHECK(world->busEffect(kEffectsBus, 0)->enabled);
    CHECK(world->busEffect(kMusicBus, 0)->enabled);

    // В пещере отзвук - из запечённых проб. Расчёт отзвука идёт в фоне в
    // настоящем времени, а секунда игры в оптимизированной сборке проходит
    // быстрее: отзвук считается сразу.
    player->setWorldPosition({0.0f, 0.1f, -32.0f});
    showcase.run(1.0f);
    world->simulateReflectionsNow();
    CHECK_FALSE(world->busEffect(kEffectsBus, 0)->enabled);
    CHECK(world->reverbBaked());
}

TEST_CASE("Showcase: in the animation yard the dummy walks by its animator, the door swings, the lift rides")
{
    Showcase showcase;
    startInArea(showcase, "Yard");
    showcase.run(0.5f);
    auto* animator = findInLevel<CharacterAnimator>(showcase, "Player");
    auto* walker = findInLevel<PlayerController>(showcase, "Player");
    REQUIRE(animator);
    REQUIRE(walker);
    CHECK(animator->current() == animator->idle);
    walker->setInputEnabled(false);
    walker->setMoveInput(0.0f, 1.0f);
    showcase.run(0.6f);
    CHECK(animator->current() == animator->walk);
    // Модель игрока гнётся: кость бедра повёрнута шагом.
    auto* thigh = findInLevel<Node3D>(showcase, "Player/Dummy/Dummy/Hips/Thigh.R");
    REQUIRE(thigh);
    CHECK(glm::angle(thigh->transform().rotation()) > glm::radians(3.0f));

    // Дверь открыта к 1.2 с своей анимации, лифт наверху к 5 с.
    showcase.run(0.7f);
    auto* hinge = findInLevel<Node3D>(showcase, "Yard/Door Hinge");
    REQUIRE(hinge);
    CHECK(hinge->transform().rotationDegrees().y == doctest::Approx(-100.0f).epsilon(0.05));
    showcase.run(3.4f);
    auto* lift = findInLevel<Node3D>(showcase, "Yard/Lift Shaft/Lift");
    REQUIRE(lift);
    CHECK(lift->worldPosition().y == doctest::Approx(2.7f).epsilon(0.05));

    // Ряд: у бегущего манекена кость бедра в шаге, последний машет поверх ходьбы.
    auto* runner = findInLevel<Node3D>(showcase, "Yard/Dummy 3/Dummy/Hips/Thigh.R");
    REQUIRE(runner);
    CHECK(glm::angle(runner->transform().rotation()) > glm::radians(3.0f));
    auto* waver = findInLevel<AnimationPlayer>(showcase, "Yard/Dummy 8");
    REQUIRE(waver);
    REQUIRE(waver->layers.size() == 1);
    auto* arm = findInLevel<Node3D>(showcase, "Yard/Dummy 8/Dummy/Hips/Spine/Chest/UpperArm.R");
    REQUIRE(arm);
    CHECK(glm::angle(arm->transform().rotation()) > glm::radians(60.0f));
    // Присевший ниже стоящего, и таз опустился, а не ушёл вбок; бегущий
    // наклонён вперёд, туда, куда смотрит.
    auto* standing = findInLevel<Node3D>(showcase, "Yard/Dummy 1/Dummy/Hips");
    auto* crouched = findInLevel<Node3D>(showcase, "Yard/Dummy 4/Dummy/Hips");
    auto* crouchedRoot = findInLevel<Node3D>(showcase, "Yard/Dummy 4");
    REQUIRE(standing);
    REQUIRE(crouched);
    REQUIRE(crouchedRoot);
    CHECK(crouched->worldPosition().y < standing->worldPosition().y - 0.2f);
    const Vec3 drift = crouched->worldPosition() - crouchedRoot->worldPosition();
    CHECK(glm::length(Vec2(drift.x, drift.z)) < 0.1f);
    auto* runnerRoot = findInLevel<Node3D>(showcase, "Yard/Dummy 3");
    auto* runnerHips = findInLevel<Node3D>(showcase, "Yard/Dummy 3/Dummy/Hips");
    auto* runnerHead = findInLevel<Node3D>(showcase, "Yard/Dummy 3/Dummy/Hips/Spine/Chest/Neck/Head");
    REQUIRE(runnerRoot);
    REQUIRE(runnerHips);
    REQUIRE(runnerHead);
    CHECK(glm::dot(runnerHead->worldPosition() - runnerHips->worldPosition(), runnerRoot->worldForward()) > 0.05f);

    // Ходьба вперёд, а не назад: нога, которая проносится вперёд, поднята
    // (колено согнуто), а опорная, уходящая назад, идёт низко.
    {
        auto* walkerRoot = findInLevel<Node3D>(showcase, "Yard/Dummy 2");
        auto* leftFoot = findInLevel<Node3D>(showcase, "Yard/Dummy 2/Dummy/Hips/Thigh.L/Shin.L/Foot.L");
        auto* rightFoot = findInLevel<Node3D>(showcase, "Yard/Dummy 2/Dummy/Hips/Thigh.R/Shin.R/Foot.R");
        REQUIRE(walkerRoot);
        REQUIRE(leftFoot);
        REQUIRE(rightFoot);
        float swingHeight = 0.0f;
        float stanceHeight = 0.0f;
        int swings = 0;
        int stances = 0;
        Vec3 before[2] = {
            walkerRoot->toLocal(leftFoot->worldPosition()),
            walkerRoot->toLocal(rightFoot->worldPosition())
        };
        for (int frame = 0; frame < kFramesPerSecond; ++frame) {
            showcase.run(kFrame);
            const Node3D* feet[2] = {leftFoot, rightFoot};
            for (int i = 0; i < 2; ++i) {
                const Vec3 now = walkerRoot->toLocal(feet[i]->worldPosition());
                // Вперёд у модели - к -Z.
                if (now.z < before[i].z) {
                    swingHeight += now.y;
                    ++swings;
                } else {
                    stanceHeight += now.y;
                    ++stances;
                }
                before[i] = now;
            }
        }
        REQUIRE(swings > 0);
        REQUIRE(stances > 0);
        CHECK(swingHeight / static_cast<float>(swings) > stanceHeight / static_cast<float>(stances) + 0.02f);
    }

    // Кабель тянется к шару: конец цепочки у шара.
    auto* tip = findInLevel<Node3D>(showcase, "Yard/Cable/Link 1/Link 2/Link 3/Link 4/Link 5/Link 6/Tip");
    auto* lure = findInLevel<Node3D>(showcase, "Yard/Lure");
    REQUIRE(tip);
    REQUIRE(lure);
    CHECK(glm::length(tip->worldPosition() - lure->worldPosition()) < 0.05f);

    // Рэгдоллы по мешу манекена: тело на каждую из 17 костей, бедро - капсула.
    // Обмякший упал с ящика, у того, что с мышцами, голова на месте.
    auto* sleeper = findInLevel<Ragdoll>(showcase, "Yard/Sleeper");
    auto* puppet = findInLevel<Ragdoll>(showcase, "Yard/Puppet");
    REQUIRE(sleeper);
    REQUIRE(puppet);
    CHECK(puppet->parts().size() == 17);
    Node* thighBone = findInLevel<Node>(showcase, "Yard/Puppet/Dummy/Hips/Thigh.L");
    REQUIRE(thighBone);
    const int thighPart = puppet->partOf(NodeRef{thighBone->id()});
    REQUIRE(thighPart >= 0);
    CHECK(puppet->parts()[static_cast<std::size_t>(thighPart)].shape == RagdollShape::Capsule);
    auto* sleeperHips = findInLevel<Node3D>(showcase, "Yard/Sleeper/Dummy/Hips");
    auto* puppetHead = findInLevel<Node3D>(showcase, "Yard/Puppet/Dummy/Hips/Spine/Chest/Neck/Head");
    REQUIRE(sleeperHips);
    REQUIRE(puppetHead);
    CHECK(sleeperHips->worldPosition().y < 0.6f);
    CHECK(puppetHead->worldPosition().y > 1.4f);

    // Игрок поворачивается туда, куда идёт: камера от первого лица на нём
    // не держит его поворот, пока не она ведёт.
    walker->setMoveInput(1.0f, 0.0f);
    showcase.run(0.5f);
    auto* player = findInLevel<Node3D>(showcase, "Player");
    REQUIRE(player);
    CHECK(player->worldForward().x > 0.9f);
}

TEST_CASE("Showcase: in the paths room characters walk the baked map, climb the ledge and keep off the swamp")
{
    Showcase showcase;
    startInArea(showcase, "Paths");
    showcase.run(0.5f);
    auto* navigation = showcase.game.system<NavigationWorld>();
    REQUIRE(navigation);
    // HUD щелчков не забирает: покрывала на весь экран только видны, и
    // щелчок посреди экрана идёт в игру (ходьба по щелчку).
    auto* screen = showcase.game.system<UiSystem>();
    auto* pointer = showcase.game.system<UiInputSystem>();
    REQUIRE(screen);
    REQUIRE(pointer);
    screen->setScreenSize({1280.0f, 720.0f});
    screen->layout();
    CHECK(pointer->controlAt({640.0f, 360.0f}) == nullptr);
    // Карта запечена и загружена: путь вдоль коридора есть.
    CHECK_FALSE(navigation->findPath(kPathsAt + Vec3(-12.0f, 0.0f, 4.0f), kPathsAt + Vec3(12.0f, 0.0f, 4.0f)).empty());
    // Болото дорогое: путь через него длиннее прямой (обходит его концы).
    const std::vector<Vec3> around = navigation->findPath(
        kPathsAt + Vec3(1.5f, 0.0f, -8.0f),
        kPathsAt + Vec3(10.5f, 0.0f, -8.0f)
    );
    REQUIRE(around.size() > 2);

    auto* eastbound = findInLevel<Node3D>(showcase, "Paths/Eastbound 1");
    auto* climber = findInLevel<Node3D>(showcase, "Paths/Climber");
    auto* swampWalker = findInLevel<Node3D>(showcase, "Paths/Swamp Walker");
    REQUIRE(eastbound);
    REQUIRE(climber);
    REQUIRE(swampWalker);
    const Vec3 start = eastbound->worldPosition();
    float highest = 0.0f;
    int inSwamp = 0;
    float swampEast = 0.0f;
    for (int i = 0; i < 20 * kFramesPerSecond; ++i) {
        showcase.run(kFrame);
        highest = std::max(highest, climber->worldPosition().y);
        // Болото - x от 4 до 8, z от -12 до -4: пешеход ходит в обход.
        const Vec3 p = swampWalker->worldPosition() - kPathsAt;
        if (p.x > 4.3f && p.x < 7.7f && p.z > -11.7f && p.z < -4.3f) {
            ++inSwamp;
        }
        swampEast = std::max(swampEast, p.x);
    }
    CHECK(inSwamp == 0);
    // И при этом ходит на другую сторону болота.
    CHECK(swampEast > 9.0f);
    // Тройка прошла коридор, лазающий побывал на уступе.
    CHECK(glm::length(eastbound->worldPosition() - start) > 5.0f);
    CHECK(highest > 1.1f);
}

TEST_CASE("Showcase: in the strategy room a frame selects units and an order sends them up the tower ladder")
{
    Showcase showcase;
    REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(kStrategyScene)}));
    showcase.run(0.5f);
    auto* screen = showcase.game.system<UiSystem>();
    REQUIRE(screen);
    screen->setScreenSize({1280.0f, 720.0f});
    auto* commanderNode = findInLevel<Node>(showcase, "Commander");
    REQUIRE(commanderNode);
    Component& commander = scriptOf(*commanderNode, "Commander");
    const auto selected = [&] {
        const MethodCallResult result = callMethod(commander, "selectedCount", {}, showcase.registry);
        REQUIRE(result.called);
        REQUIRE(result.value);

        return std::get<int>(*result.value);
    };
    // Рамка на весь экран - все юниты.
    CHECK(callMethod(
              commander,
              "selectInRect",
              std::vector<PropertyValue>{Vec2(0.0f), Vec2(1280.0f, 720.0f)},
              showcase.registry
    )
              .called);
    CHECK(selected() == kStrategyUnits);
    auto* ring = findInLevel<Node>(showcase, "Unit 1/Selection Ring");
    REQUIRE(ring);
    CHECK(ring->active());

    // Приказ на башню: юниты лезут туда по лестнице.
    CHECK(callMethod(commander, "orderTo", std::vector<PropertyValue>{Vec3(-12.0f, 1.6f, -11.0f)}, showcase.registry)
              .called);
    float highest = 0.0f;
    for (int i = 0; i < 25 * kFramesPerSecond; ++i) {
        showcase.run(kFrame);
        for (int unit = 1; unit <= kStrategyUnits; ++unit) {
            if (auto* node = findInLevel<Node3D>(showcase, ("Unit " + std::to_string(unit)).c_str())) {
                highest = std::max(highest, node->worldPosition().y);
            }
        }
    }
    CHECK(highest > 1.4f);

    // Щелчок мимо всех - выделение снимается.
    CHECK(callMethod(commander, "selectInRect", std::vector<PropertyValue>{Vec2(5.0f), Vec2(6.0f)}, showcase.registry)
              .called);
    CHECK(selected() == 0);
    CHECK_FALSE(ring->active());
}

TEST_CASE(
    "Showcase: the world stands on a terrain - flat under the quarters, rock on the terraces, snow on the "
    "peak, a hole over the cave, and the player walks on it"
)
{
    Showcase showcase;
    startInArea(showcase, "Hills");
    showcase.run(0.5f);
    auto* terrain = findInLevel<Terrain>(showcase, "Terrain");
    REQUIRE(terrain);
    // Под площадками кварталов земля чуть ниже их полов.
    for (const WorldArea& area : kWorldAreas) {
        if (std::string_view(area.name) == "Hills") {
            continue;
        }
        CAPTURE(area.name);
        const auto height = terrain->heightAt(area.at.x, area.at.z);
        REQUIRE(height);
        CHECK(*height == doctest::Approx(-kGroundBelowFloors).epsilon(0.01));
    }
    // Под станциями кольца поезда тоже ровно.
    for (const SplinePoint& station : railRing()) {
        CAPTURE(station.position.x);
        CAPTURE(station.position.z);
        const auto height = terrain->heightAt(station.position.x, station.position.z);
        REQUIRE(height);
        CHECK(*height == doctest::Approx(-kGroundBelowFloors).epsilon(0.01));
    }
    // Между кварталами холмы, у края горы.
    CHECK(*terrain->heightAt(-45.0f, -30.0f) > 1.0f);
    CHECK(*terrain->heightAt(0.0f, -200.0f) > 20.0f);

    // На вершине (самой высокой точке у её середины) лежит снег.
    Vec3 peak = kHillsAt + kErodedPeak;
    float top = 0.0f;
    for (float dx = -4.0f; dx <= 4.0f; dx += 0.25f) {
        for (float dz = -4.0f; dz <= 4.0f; dz += 0.25f) {
            const Vec3 point = kHillsAt + kErodedPeak + Vec3(dx, 0.0f, dz);
            if (const float height = *terrain->heightAt(point.x, point.z); height > top) {
                top = height;
                peak = point;
            }
        }
    }
    CHECK(top > kPeakSnow + kSnowFade);
    CHECK(terrain->layerAt(peak.x, peak.z) == kSnowLayer);
    CHECK(terrain->layerAt(kHillsAt.x, kHillsAt.z) == kDirtLayer);
    // На террасах есть и ровные площадки (трава), и крутые подъёмы (камень).
    bool grass = false;
    bool rock = false;
    for (float x = -8.0f; x <= 8.0f; x += 0.25f) {
        const Vec3 point = kHillsAt + kTerracedHill + Vec3(x, 0.0f, 0.0f);
        grass = grass || terrain->layerAt(point.x, point.z) == kGrassLayer;
        rock = rock || terrain->layerAt(point.x, point.z) == kRockLayer;
    }
    CHECK(grass);
    CHECK(rock);
    // Над устьем пещеры дыра, внутри тоннеля и перед ним - нет.
    const Vec3 mouth = kHillsAt + kCaveMouth;
    CHECK(terrain->holeAt(mouth.x, mouth.z + 0.5f));
    CHECK_FALSE(terrain->holeAt(mouth.x, mouth.z - 4.0f));

    // Игрок стоит на холме, а в пещере - на её полу, а не на холме над ней.
    auto* player = findInLevel<Node3D>(showcase, "Player");
    REQUIRE(player);
    const Vec3 hill = kHillsAt + kTerracedHill;
    player->setWorldPosition({hill.x, *terrain->heightAt(hill.x, hill.z) + 0.5f, hill.z});
    showcase.run(1.0f);
    CHECK(player->worldPosition().y == doctest::Approx(*terrain->heightAt(hill.x, hill.z)).epsilon(0.05));
    player->setWorldPosition(mouth + Vec3(0.0f, 0.1f, -3.0f));
    for (int i = 0; i < 2 * kFramesPerSecond; ++i) {
        player->setWorldPosition(player->worldPosition() + Vec3(0.0f, 0.0f, 3.0f * kFrame));
        showcase.run(kFrame);
    }
    CHECK(player->worldPosition().z > mouth.z + 2.0f);
    CHECK(player->worldPosition().y < 0.5f);
}

TEST_CASE(
    "Showcase: trees and bushes stand on the ground off the quarters, grass grows off the floors, a punch fells a tree"
)
{
    Showcase showcase;
    startInArea(showcase, "Forest");
    showcase.run(0.5f);
    auto* terrain = findInLevel<Terrain>(showcase, "Terrain");
    auto* foliage = findInLevel<Foliage>(showcase, "Vegetation");
    REQUIRE(terrain);
    REQUIRE(foliage);
    REQUIRE(foliage->current());
    CHECK(foliage->current()->kinds.size() == 3);
    const std::span<const FoliageInstance> instances = foliage->instances();
    // Лес на сотни деревьев: часть места под рощи заняли кварталы и долина "Транспорта".
    CHECK(instances.size() > 900);
    for (const FoliageInstance& instance : instances) {
        // Чуть утоплены в землю: на склоне низ ствола не висит.
        CHECK(std::abs(instance.position.y - *terrain->heightAt(instance.position.x, instance.position.z)) < 0.1f);
        for (const WorldArea& area : kWorldAreas) {
            const Vec2 outside = glm::abs(Vec2(instance.position.x, instance.position.z) - Vec2(area.at.x, area.at.z))
                                 - Vec2(area.size.x, area.size.z) * 0.5f;
            CHECK((area.wild || outside.x > 0.0f || outside.y > 0.0f));
        }
    }

    // Трава: на поляне (в стороне от дороги к её середине) есть, на площадке
    // деревни нет.
    const TerrainData* ground = terrain->terrainData();
    REQUIRE(ground);
    const auto densityAt = [&](const Vec3& point) {
        const int side = ground->settings.detailResolution;
        const auto texel = [&](float world) {
            return static_cast<int>((world + kTerrainSide * 0.5f) / kTerrainSide * static_cast<float>(side));
        };

        return ground->densities[kGrassDetail][static_cast<std::size_t>(texel(point.z) * side + texel(point.x))];
    };
    CHECK(densityAt(kForestAt + Vec3(0.0f, 0.0f, 10.0f)) > 0);
    CHECK(densityAt(kVillageAt) == 0);

    // Удар по дереву опушки: экземпляр пропадает вместе со стволом.
    auto* player = findInLevel<Node3D>(showcase, "Player");
    REQUIRE(player);
    const Vec3 trunk = kForestAt + Vec3(14.0f, 0.0f, 0.0f);
    player->setWorldPosition(trunk + Vec3(-1.0f, 0.1f, 0.0f));
    player->transform().setRotation(glm::angleAxis(-glm::half_pi<float>(), math::kWorldUp));
    showcase.run(0.5f);
    const std::size_t before = foliage->instances().size();
    Component* punch = scriptComponent(*player, "PlayerPunch");
    REQUIRE(punch);
    CHECK(callMethod(*punch, "punchNow", {}, showcase.registry).called);
    showcase.run(0.5f);
    CHECK(foliage->instances().size() == before - 1);
    const auto hit = showcase.game.system<PhysicsWorld>()->raycast(
        trunk + Vec3(-2.0f, 1.0f, 0.0f),
        {1.0f, 0.0f, 0.0f},
        4.0f,
        {.ignore = {player->id()}}
    );
    CHECK_FALSE((hit && foliage->instanceAt(*hit)));
}

TEST_CASE("Showcase: on the meadow the blast blows out in pulses, the wind sound follows it, smoke drifts")
{
    Showcase showcase;
    startInArea(showcase, "Wind");
    auto* blast = findInLevel<Node3D>(showcase, "Wind/Blast");
    auto* sound = findInLevel<AudioSource>(showcase, "World Wind");
    auto* drifting = findInLevel<ParticleEmitter>(showcase, "Wind/Chimney Wind/Smoke");
    auto* still = findInLevel<ParticleEmitter>(showcase, "Wind/Chimney Still/Smoke");
    REQUIRE(blast);
    REQUIRE(sound);
    REQUIRE(drifting);
    REQUIRE(still);
    WindSystem& wind = *showcase.game.system<WindSystem>();
    // Трава у мины, в двух метрах от неё.
    const Vec3 nearMine = blast->worldPosition() + Vec3(2.0f, 0.5f, 0.0f);
    float calmest = std::numeric_limits<float>::max();
    float strongest = 0.0f;
    float loudest = 0.0f;
    // Окно чуть больше периода взрыва: один взрыв и затишье после.
    for (int i = 0; i < 60; ++i) {
        showcase.run(0.1f);
        const float speed = glm::length(wind.velocityAt(nearMine));
        calmest = std::min(calmest, speed);
        strongest = std::max(strongest, speed);
        loudest = std::max(loudest, sound->volume());
    }
    // Ветер мира - около 3 м/с с порывами; пик взрыва короткий и попадает
    // между отсчётами, но и так добавляет больше 6.
    CHECK(strongest > calmest + 6.0f);
    CHECK(loudest > 0.3f);
    // Дым с модулем ветра уходит вбок, без него - поднимается прямо.
    const auto sideways = [](const ParticleEmitter& emitter) {
        float sum = 0.0f;
        for (const Vec3& velocity : emitter.particles().velocities) {
            sum += glm::length(Vec2(velocity.x, velocity.z));
        }

        return emitter.particleCount() > 0 ? sum / static_cast<float>(emitter.particleCount()) : 0.0f;
    };
    CHECK(sideways(*drifting) > sideways(*still) + 1.0f);
}

TEST_CASE("Showcase: on the meadow the flag flies in the wind, the curtain sways and the rope sags between its posts")
{
    Showcase showcase;
    startInArea(showcase, "Wind");
    auto* flag = findInLevel<Cloth>(showcase, "Wind/Flag");
    auto* curtain = findInLevel<Cloth>(showcase, "Wind/Curtain");
    auto* rope = findInLevel<Rope>(showcase, "Wind/Rope");
    auto* hanging = findInLevel<Rope>(showcase, "Wind/Hanging Rope");
    REQUIRE(flag);
    REQUIRE(curtain);
    REQUIRE(rope);
    REQUIRE(hanging);
    // Игрок с камерой - у ткани: дальняя ткань по бюджету скорости замирает.
    auto* player = findInLevel<Node3D>(showcase, "Player");
    REQUIRE(player);
    player->setWorldPosition(kWindAt + Vec3(8.0f, 0.5f, 2.0f));
    showcase.run(1.0f);
    REQUIRE(flag->vertexCount() > 0);
    CHECK_FALSE(flag->frozen());
    const int row = static_cast<int>(kClothGridSegments) + 1;
    // Свободный край флага ходит на ветру и от взрывов: за окно больше
    // периода взрыва он хоть раз уходит от древка вбок.
    const int tip = row / 2 * row + row - 1;
    const Vec3 pole = flag->vertexPosition(row / 2 * row);
    float sideways = 0.0f;
    for (int i = 0; i < 60; ++i) {
        showcase.run(0.1f);
        const Vec3 away = flag->vertexPosition(tip) - pole;
        sideways = std::max(sideways, std::abs(away.z));
    }
    CHECK(sideways > 0.3f);
    // Закреплённое на месте, свободное провисло.
    CHECK(glm::length(flag->vertexPosition(row / 2 * row) - pole) < 1e-3f);
    CHECK(curtain->vertexPosition(0).y > curtain->vertexPosition(row * row - 1).y + 2.0f);
    CHECK(rope->point(0.5f).y < rope->point(0.0f).y - 0.5f);
    CHECK(hanging->point(1.0f).y < hanging->point(0.0f).y - 2.0f);
}

TEST_CASE("Showcase: trees and bushes have levels of detail and baked impostors for the distance")
{
    Showcase showcase;
    ResourceDatabase& database = showcase.project->resources();
    for (const char* name : {"Pine", "Oak", "Bush"}) {
        CAPTURE(name);
        const fs::path model = fs::path("models") / (std::string(name) + ".gltf");
        const ResourceId id = database.id(model);
        REQUIRE(id != 0);
        REQUIRE(showcase.services.resources().get<ModelData>(id).data);
        const std::string key = std::string(kinds::kMesh) + ":" + name;
        const auto mesh = database.subresources(id).find(key);
        REQUIRE(mesh != database.subresources(id).end());
        const MeshData* data = showcase.services.resources().get<MeshData>(mesh->second).data;
        REQUIRE(data);
        CHECK(data->lods.size() >= 2);
        const ResourceId set = database.id(fs::path(model.string() + std::string(kImpostorFileExtension)));
        REQUIRE(set != 0);
        const ImpostorSetData* impostors = showcase.services.resources().get<ImpostorSetData>(set).data;
        REQUIRE(impostors);
        // В модели один меш - и картинка одна.
        REQUIRE(impostors->meshes.size() == 1);
        const ImpostorData*
            picture = showcase.services.resources().get<ImpostorData>(impostors->meshes.begin()->second).data;
        REQUIRE(picture);
        CHECK(picture->frameSize == kShowcaseImpostorFrame);
        CHECK(picture->screenSize > 0.0f);
    }
}

TEST_CASE("Showcase: every level has its own clouds, sun rays, lens light and bounced light")
{
    Showcase showcase;
    std::set<ResourceId> skies;
    for (const char* file : {kWorldScene, kSunsetScene, kGladeScene, kStrategyScene}) {
        CAPTURE(file);
        REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(file)}));
        showcase.run(0.1f);
        auto* environment = findInLevel<Environment>(showcase, "Environment");
        REQUIRE(environment);
        CHECK(environment->sky.id != builtin::kDefaultSkyMaterial);
        skies.insert(environment->sky.id);
        auto* camera = findInLevel<Camera3D>(showcase, "Camera");
        REQUIRE(camera);
        CHECK(camera->postProcess().overridden("lightShafts.enabled"));
        CHECK(camera->postProcess().overridden("lensFlare.enabled"));
        // В мире отражённый свет - у каждого квартала свой.
        const bool world = std::string_view(file) == kWorldScene;
        CHECK(findInLevel<GiVolume>(showcase, world ? "Workshop/Bounced Light" : "Bounced Light") != nullptr);
    }
    CHECK(skies.size() == 4);
}

TEST_CASE(
    "Showcase: in the range a shot leaves a hole on the target, a crate carries its hole, paint stays on the wall"
)
{
    Showcase showcase;
    startInArea(showcase, "Range");
    auto* player = findInLevel<Node3D>(showcase, "Player");
    REQUIRE(player);
    Component* gun = scriptComponent(*player, "PlayerGun");
    REQUIRE(gun);
    DecalSystem* decals = player->scene()->system<DecalSystem>();
    REQUIRE(decals);
    // Перед средней мишенью, взгляд от первого лица вдоль -Z.
    player->setWorldPosition(kRangeAt + Vec3(0.0f, 0.1f, -4.0f));
    showcase.run(1.0f);
    const std::size_t before = decals->count();
    REQUIRE(callMethod(*gun, "shoot", {}, showcase.registry).called);
    REQUIRE(decals->count() == before + 1);
    // След привязан к щиту: коробка - в его осях.
    const DecalSystem::Pooled& shot = decals->pooled().back();
    const auto* board = dynamic_cast<const Node3D*>(player->scene()->find(shot.attached));
    REQUIRE(board);
    const Vec3 hole = Vec3(board->worldMatrix() * shot.box[3]) - kRangeAt;
    CHECK(std::abs(hole.x) < 0.3f);
    CHECK(hole.z == doctest::Approx(-8.95f).epsilon(0.01));

    // Перед средним ящиком на полке: выстрел толкает его, след едет с ним.
    player->setWorldPosition(kRangeAt + Vec3(-8.0f, 0.1f, 1.0f));
    showcase.run(1.0f);
    auto* crate = findInLevel<Node3D>(showcase, "Range/Shelf/Crate 2");
    REQUIRE(crate);
    const Vec3 crateBefore = crate->worldPosition();
    showcase.run(0.2f);
    REQUIRE(callMethod(*gun, "shoot", {}, showcase.registry).called);
    CHECK(decals->pooled().back().attached == crate->id());
    showcase.run(1.0f);
    CHECK(crate->worldPosition().z < crateBefore.z - 0.01f);

    // Краскомёт за несколько секунд оставляет на стене справа брызги.
    showcase.run(4.0f);
    const bool painted = std::ranges::any_of(decals->pooled(), [](const DecalSystem::Pooled& decal) {
        return decal.box[3].x > kRangeAt.x + 10.0f;
    });
    CHECK(painted);
}

TEST_CASE("Showcase: the train goes round the world on its spline, the fence stands, the wire sparks, the dolly rides")
{
    Showcase showcase;
    startInArea(showcase, "Rails");
    auto* train = findInLevel<Node3D>(showcase, "Railway/Train");
    auto* rails = findInLevel<Spline>(showcase, kRailLoop);
    REQUIRE(train);
    REQUIRE(rails);
    // Полотно уложено, столбы расставлены (созданы кодом при входе в сцену).
    CHECK(findInLevel<MeshRenderer>(showcase, kRailLoop)->runtimeMesh().id != 0);
    CHECK(findInLevel<SplineScatter>(showcase, "Rails/Fence")->instances().size() > 10);
    showcase.run(1.0f);
    const Vec3 start = train->worldPosition();
    float farthest = 0.0f;
    for (int i = 0; i < 6; ++i) {
        showcase.run(0.5f);
        const Vec3 at = train->worldPosition();
        farthest = std::max(farthest, glm::length(rails->pointAt(rails->nearestDistance(at)) - at));
    }
    CHECK(glm::length(train->worldPosition() - start) > 2.0f);
    CHECK(farthest < 0.05f);
    CHECK(findInLevel<ParticleEmitter>(showcase, "Rails/Wire")->particleCount() > 0);

    // В зоне у забора камера на рельсе: стоит на его прямой x = -19, y = 3.
    auto* player = findInLevel<Node3D>(showcase, "Player");
    auto* dolly = findInLevel<Node3D>(showcase, "Rails/Dolly Rig");
    REQUIRE(player);
    REQUIRE(dolly);
    player->setWorldPosition(kRailsAt + Vec3(-14.0f, 0.1f, -4.0f));
    showcase.run(1.0f);
    const Vec3 onTrack = dolly->worldPosition() - kRailsAt;
    CHECK(onTrack.x == doctest::Approx(-19.0f).epsilon(0.01));
    CHECK(onTrack.y == doctest::Approx(3.0f).epsilon(0.01));
    CHECK(onTrack.z == doctest::Approx(-4.0f).epsilon(0.05));
}

TEST_CASE("Showcase: each booth of the looks gallery changes the picture by its own volume")
{
    Showcase showcase;
    startInArea(showcase, "Looks");
    showcase.run(0.1f);
    auto* camera = findInLevel<Camera3D>(showcase, "Camera");
    REQUIRE(camera);
    const PostProcessSystem* system = camera->scene()->system<PostProcessSystem>();
    REQUIRE(system);
    const auto inside = [&](const char* booth) {
        auto* node = findInLevel<Node3D>(showcase, std::string("Looks/") + booth);
        REQUIRE(node);

        return system->settingsAt(camera, node->worldPosition() + Vec3(0.0f, 1.0f, 0.0f));
    };
    CHECK(inside("Occlusion").ambientOcclusion.intensity == doctest::Approx(2.0f));
    CHECK(inside("Focus").depthOfField.enabled);
    CHECK(inside("Toon").outline.enabled);
    CHECK(inside("Retro").pixelate.enabled);
    CHECK(inside("Retro").posterize.enabled);
    CHECK(inside("Noir").colorGrading.saturation == doctest::Approx(0.0f));
    CHECK(inside("Noir").filmGrain.enabled);
    CHECK(findInLevel<FogVolume>(showcase, "Looks/Fog Room/Fog") != nullptr);
    CHECK(findInLevel<GiVolume>(showcase, "Looks/Light Room/Bounced Light") != nullptr);
    // У входа ни одна будка не действует.
    const PostProcessEffects start = system->settingsAt(camera, kLooksAt + Vec3(0.0f, 1.0f, 8.0f));
    CHECK_FALSE(start.outline.enabled);
    CHECK_FALSE(start.pixelate.enabled);
    CHECK_FALSE(start.depthOfField.enabled);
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
          kWorldScene,
          kSunsetScene,
          kGladeScene,
          kStrategyScene,
          "prefabs/Travel.yprefab",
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
        // Кадры с ходом времени: первый готовит таблицы атмосферы и свет
        // неба, за остальные глаз привыкает к свету (к темноте - около
        // ступени в секунду), а пробы GI успевают сняться.
        constexpr int kFrames = 60;
        constexpr float kFrameSeconds = 0.1f;
        for (int i = 0; i < kFrames; ++i) {
            game.updateTransforms();
            FrameData frame = extractFrame(game, static_cast<float>(kWidth) / static_cast<float>(kHeight));
            frame.deltaTime = kFrameSeconds;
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
// На любой частоте кадров обе ноги по очереди выходят вперёд на лестнице
// (на частом кадре контроллер в отдельные кадры почти не сдвигается, и
// ходьба заново начиналась с первого кадра - ноги замирали), а прыжок
// одной высоты.
TEST_CASE("Showcase: on the yard stairs both legs step forward and a jump is as high at any frame rate")
{
    for (const float fps : {20.0f, 60.0f, 144.0f, 240.0f}) {
        CAPTURE(fps);
        Showcase showcase;
        startInArea(showcase, "Yard");
        showcase.run(0.5f);
        auto* player = findInLevel<Node3D>(showcase, "Player");
        auto* walker = findInLevel<PlayerController>(showcase, "Player");
        auto* left = findInLevel<Node3D>(showcase, "Player/Dummy/Dummy/Hips/Thigh.L/Shin.L/Foot.L");
        auto* right = findInLevel<Node3D>(showcase, "Player/Dummy/Dummy/Hips/Thigh.R/Shin.R/Foot.R");
        REQUIRE(player);
        REQUIRE(walker);
        REQUIRE(left);
        REQUIRE(right);
        player->setWorldPosition(kYardAt + Vec3(-12.0f, 0.1f, 11.2f));
        showcase.run(0.3f);
        walker->setInputEnabled(false);
        walker->setMoveInput(0.0f, 1.0f);
        // Вперёд стопы - к -Z в осях персонажа.
        float leftAhead = 0.0f;
        float rightAhead = 0.0f;
        for (int i = 0; i < static_cast<int>(3.0f * fps); ++i) {
            showcase.game.advance(1.0f / fps);
            if (static_cast<float>(i) > fps * 0.8f) {
                leftAhead = std::min(leftAhead, player->toLocal(left->worldPosition()).z);
                rightAhead = std::min(rightAhead, player->toLocal(right->worldPosition()).z);
            }
        }
        CHECK(leftAhead < -0.15f);
        CHECK(rightAhead < -0.15f);

        walker->setMoveInput(0.0f, 0.0f);
        player->setWorldPosition(kYardAt + Vec3(0.0f, 0.1f, 14.0f));
        for (int i = 0; i < static_cast<int>(fps); ++i) {
            showcase.game.advance(1.0f / fps);
        }
        const float base = player->worldPosition().y;
        walker->jump();
        float apex = base;
        for (int i = 0; i < static_cast<int>(1.5f * fps); ++i) {
            showcase.game.advance(1.0f / fps);
            apex = std::max(apex, player->worldPosition().y);
        }
        CHECK(apex - base == doctest::Approx(walker->jumpHeight()).epsilon(0.02));
    }
}

// Кадры подъёма манекена по лестнице двора сбоку, в temp/stairs-1NN.png:
// походку на ступеньках видно глазами, а не только по высотам стоп.
TEST_CASE("Showcase: stairs frames" * doctest::skip())
{
    Showcase showcase;
    startInArea(showcase, "Yard");
    showcase.run(0.5f);
    auto* player = findInLevel<Node3D>(showcase, "Player");
    auto* walker = findInLevel<PlayerController>(showcase, "Player");
    REQUIRE(player);
    REQUIRE(walker);
    player->setWorldPosition(kYardAt + Vec3(-12.0f, 0.1f, 11.2f));
    Node3D& side = at(*player->scene()->root(), "Side Rig", Vec3(0.0f));
    auto& follow = side.addComponent<FollowCamera>();
    follow.setTarget({player->id()});
    follow.setOffset({2.5f, 0.6f, 0.0f});
    follow.setOffsetSpace(FollowSpace::World);
    follow.setLookAtTarget(true);
    follow.setPriority(1000);
    showcase.run(0.5f);
    walker->setInputEnabled(false);
    // Камера сбоку смотрит к -X: её право - это -Z, вверх по лестнице.
    walker->setMoveInput(1.0f, 0.0f);
    for (int frame = 0; frame < 60; ++frame) {
        showcase.run(0.05f);
        snapshot(showcase.game, fs::temp_directory_path() / ("stairs-" + std::to_string(100 + frame) + ".png"));
    }
}

// Снимки будок галереи вида: игрок у входа в каждую, /tmp/showcase-looks-*.png.
TEST_CASE("Showcase: looks snapshots" * doctest::skip())
{
    Showcase showcase;
    startInArea(showcase, "Looks");
    showcase.run(0.5f);
    for (const char* booth : {"Occlusion", "Focus", "Toon", "Retro", "Noir", "Fog Room", "Light Room"}) {
        auto* player = findInLevel<Node3D>(showcase, "Player");
        auto* target = findInLevel<Node3D>(showcase, std::string("Looks/") + booth);
        REQUIRE(player);
        REQUIRE(target);
        player->setWorldPosition(target->worldPosition() + Vec3(0.0f, 0.1f, 0.5f));
        // Глаз привыкает к тёмной комнате медленнее, чем к свету.
        showcase.run(5.0f);
        std::string name = booth;
        std::ranges::replace(name, ' ', '-');
        const fs::path file = fs::temp_directory_path() / ("showcase-looks-" + name + ".png");
        if (snapshot(showcase.game, file)) {
            MESSAGE("written " << file.string());
        }
    }
}

// Мир с высоты из нескольких точек: ландшафт, холмы, кварталы вдали.
TEST_CASE("Showcase: world snapshots" * doctest::skip())
{
    Showcase showcase;
    REQUIRE(showcase.scenes().start(Ref<SceneFile>{showcase.id(kWorldScene)}));
    showcase.run(0.5f);
    Node* level = showcase.scenes().current();
    REQUIRE(level);
    auto& look = at(*level, "Snapshot Target", Vec3(0.0f));
    auto& eye = at(*level, "Snapshot Eye", Vec3(0.0f));
    auto& rig = eye.addComponent<StaticCamera>();
    rig.setTarget({look.id()});
    rig.setPriority(100);
    int shot = 0;
    for (const auto& [from, to] : std::vector<std::pair<Vec3, Vec3>>{
             // Вход в "Холмы" с дороги: террасы слева, вершина справа.
             {kHillsAt + Vec3(0.0f, 3.0f, -30.0f), kHillsAt + Vec3(0.0f, 2.0f, 0.0f)},
             // Сверху на весь квартал.
             {kHillsAt + Vec3(0.0f, 40.0f, -45.0f), kHillsAt},
             // Устье пещеры по ущелью.
             {kHillsAt + kCaveMouth + Vec3(0.0f, 2.0f, -10.0f), kHillsAt + kCaveMouth + Vec3(0.0f, 1.0f, 0.0f)},
             // Обрыв с осыпью.
             {kHillsAt + kCliff + Vec3(10.0f, 3.0f, -12.0f), kHillsAt + kCliff},
             // Мир с высоты: деревня и кварталы, горы по краю.
             {{0.0f, 70.0f, 150.0f}, Vec3(0.0f)},
             {{-110.0f, 30.0f, -20.0f}, Vec3(40.0f, 0.0f, 0.0f)},
             // Поляна "Леса" с опушкой и рощи за ней.
             {kForestAt + Vec3(16.0f, 2.0f, -10.0f), kForestAt + Vec3(-10.0f, 3.0f, 4.0f)},
             // Трава и цветы вблизи.
             {kForestAt + Vec3(4.0f, 1.2f, -6.0f), kForestAt + Vec3(-2.0f, 0.3f, 2.0f)},
             // Лес на холмах с высоты: вдали импостеры.
             {{-40.0f, 25.0f, 20.0f}, {-150.0f, 5.0f, 90.0f}},
             // Квартал "Транспорт" сверху: полигон слева, трасса справа.
             {kMotorAt + Vec3(0.0f, 60.0f, 70.0f), kMotorAt},
             // Полигон от машин у въезда.
             {kMotorAt + Vec3(-52.0f, 3.0f, 34.0f), kMotorAt + Vec3(-55.0f, 0.5f, 5.0f)},
             // Машина у респавна в деревне.
             {kVillageAt + Vec3(0.0f, 2.5f, 20.0f), kVillageAt + Vec3(-6.0f, 0.5f, 12.0f)},
         }) {
        eye.transform().setPosition(from);
        look.transform().setPosition(to);
        showcase.run(2.0f);
        const fs::path file = fs::temp_directory_path() / ("showcase-world-" + std::to_string(++shot) + ".png");
        if (snapshot(showcase.game, file)) {
            MESSAGE("written " << file.string());
        }
    }
}

// Импостеры деревьев и куста витрины (по умолчанию пропущен): печёт их, как
// редактор, прямо в папку примера - файлы *.gltf.yimpostor рядом с моделями.
TEST_CASE("Showcase: bake impostors" * doctest::skip())
{
    if (!isBuilt(GraphicsApi::OpenGL) || !platform::initialize()) {
        return;
    }
    {
        // Старые файлы - заново: перегенерация пишет их .meta без ID вложенных
        // картинок, и игра их не нашла бы.
        for (const char* name : {"Pine", "Oak", "Bush"}) {
            const fs::path file = kShowcase / "models"
                                  / (std::string(name) + ".gltf" + std::string(kImpostorFileExtension));
            fs::remove(file);
            fs::remove(fs::path(file.string() + std::string(ResourceDatabase::metaExtension())));
        }
        test::EngineRegistry registry;
        SceneSerializer serializer{registry};
        Input input;
        EngineServices services{input, registry};
        GameModule gameModule{registry};
        editor::EditorSession session{services, serializer, gameModule};
        REQUIRE(session.open(*Project::open(kShowcase, registry)));
        prepareWindowForApi(GraphicsApi::OpenGL);
        Window window(
            WindowDesc{.title = "impostors", .width = 64, .height = 64, .visible = false, .api = GraphicsApi::OpenGL}
        );
        Renderer renderer(GraphicsApi::OpenGL, createDevice(GraphicsApi::OpenGL, window), nullptr);
        const std::vector<fs::path> files =
            {"models/Pine.gltf.yimpostor", "models/Oak.gltf.yimpostor", "models/Bush.gltf.yimpostor"};
        constexpr int kMaxFrames = 5000;
        const auto baked = [&] {
            return std::ranges::all_of(files, [](const fs::path& file) {
                return fs::exists(kShowcase / file);
            });
        };
        for (int frame = 0; frame < kMaxFrames && !baked(); ++frame) {
            session.impostorBaking().update(renderer);
        }
        CHECK(baked());
    }
    platform::shutdown();
}

TEST_CASE("Showcase: snapshots" * doctest::skip())
{
    for (const char* scene : {kWorldScene, kSunsetScene, kGladeScene, kStrategyScene}) {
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

TEST_CASE("Showcase: the dummy walks up the yard stairs step by step, not hopping")
{
    Showcase showcase;
    startInArea(showcase, "Yard");
    showcase.run(0.5f);
    auto* player = findInLevel<Node3D>(showcase, "Player");
    auto* walker = findInLevel<PlayerController>(showcase, "Player");
    auto* animator = findInLevel<CharacterAnimator>(showcase, "Player");
    auto* left = findInLevel<Node3D>(showcase, "Player/Dummy/Dummy/Hips/Thigh.L/Shin.L/Foot.L");
    auto* right = findInLevel<Node3D>(showcase, "Player/Dummy/Dummy/Hips/Thigh.R/Shin.R/Foot.R");
    REQUIRE(player);
    REQUIRE(walker);
    REQUIRE(animator);
    REQUIRE(left);
    REQUIRE(right);
    // У подножия лестницы, лицом к ней: ступени поднимаются к -Z.
    player->setWorldPosition(kYardAt + Vec3(-12.0f, 0.1f, 11.2f));
    showcase.run(0.3f);
    walker->setInputEnabled(false);
    walker->setMoveInput(0.0f, 1.0f);
    float highestLeft = 0.0f;
    float highestRight = 0.0f;
    auto* physics = showcase.game.system<PhysicsWorld>();
    REQUIRE(physics);
    // Высота стопы над землёй под ней.
    const auto clearance = [&](const Node3D& foot) {
        const Vec3 position = foot.worldPosition();
        const auto hit = physics->raycast(
            position + Vec3(0.0f, 0.5f, 0.0f),
            Vec3(0.0f, -1.0f, 0.0f),
            3.0f,
            {.ignore = NodeRef{player->id()}}
        );
        return hit ? position.y - hit->point.y : 0.0f;
    };
    float hanging = 0.0f;
    // Носок проносимой ноги (на 15 см впереди и 8 см ниже лодыжки) не
    // уходит в ступеньку: колено поднимается до неё.
    float lowestToe = 1.0f;
    float lastZ[2] = {0.0f, 0.0f};
    const Node3D* feet[2] = {left, right};
    // До площадки наверху: 5.6 м по лестнице на скорости ходьбы.
    for (int frame = 0; frame < 200; ++frame) {
        showcase.run(kFrame);
        for (int f = 0; f < 2; ++f) {
            const Vec3 local = player->toLocal(feet[f]->worldPosition());
            const bool swinging = frame > 0 && local.z < lastZ[f] - 0.001f;
            lastZ[f] = local.z;
            // Опорная и задняя нога не висит над нижней ступенькой: стопа над
            // землёй не выше толчка анимации (на ровном - около 0.27 м).
            if (!swinging && player->worldPosition().y > 0.1f) {
                hanging = std::max(hanging, clearance(*feet[f]));
            }
            if (swinging && player->worldPosition().y > 0.1f) {
                const Vec3 toe = feet[f]->worldPosition() + player->worldForward() * 0.15f - Vec3(0.0f, 0.08f, 0.0f);
                const auto hit = physics->raycast(
                    toe + Vec3(0.0f, 1.0f, 0.0f),
                    Vec3(0.0f, -1.0f, 0.0f),
                    3.0f,
                    {.ignore = NodeRef{player->id()}}
                );
                if (hit) {
                    lowestToe = std::min(lowestToe, toe.y - hit->point.y);
                }
            }
        }
        // Кромка ступеньки не подбрасывает: всю дорогу ходьба, не прыжок.
        CHECK_FALSE(walker->isAirborne());
        CHECK(animator->current() == animator->walk);
        highestLeft = std::max(highestLeft, left->worldPosition().y);
        highestRight = std::max(highestRight, right->worldPosition().y);
    }
    // Наверху, и обе ноги поднялись по ступеням, а не одна.
    CHECK(player->worldPosition().y == doctest::Approx(kYardStairTop).epsilon(0.02));
    CHECK(highestLeft > kYardStairTop);
    CHECK(highestRight > kYardStairTop);
    CHECK(hanging < 0.35f);
    CHECK(lowestToe > -0.02f);
}

namespace {

// Кадр витрины с зажатыми клавишами keys (действия - из настроек проекта).
void frameWithKeys(Showcase& showcase, InputFeeder& feeder, std::initializer_list<Key> keys)
{
    feeder.beginFrame();
    for (const Key key : keys) {
        feeder.keyDown(key);
    }
    feeder.updateActions(inputSettingsOf(showcase.services));
    showcase.services.resources().publishLoaded();
    showcase.game.advance(kFrame);
    feeder.beginFrame();
    for (const Key key : keys) {
        feeder.keyUp(key);
    }
    feeder.updateActions(inputSettingsOf(showcase.services));
}

} // namespace

TEST_CASE("Showcase: the car at the spawn takes the player on E, drives on W and lets them out on E")
{
    Showcase showcase;
    startInArea(showcase, "Village");
    showcase.run(1.0f);
    auto* player = findInLevel<Node3D>(showcase, "Player");
    auto* car = findInLevel<Node3D>(showcase, "Village/Village Car");
    auto* interactor = findInLevel<Interactor>(showcase, "Player");
    auto* view = findInLevel<ThirdPersonCamera>(showcase, "Third Person Rig");
    REQUIRE(player);
    REQUIRE(car);
    REQUIRE(interactor);
    REQUIRE(view);
    auto* controller = car->getComponent<VehicleController>();
    REQUIRE(controller);
    CHECK_FALSE(controller->inputEnabled());

    // Игрок слева от машины смотрит на неё: E сажает за руль.
    player->setWorldPosition(worldOf(*car, Vec3(-3.0f, 0.0f, 0.0f)) * Vec3(1.0f, 0.0f, 1.0f) + Vec3(0.0f, 0.1f, 0.0f));
    view->setYawPitch(90.0f, -15.0f);
    showcase.run(0.5f);
    REQUIRE(interactor->current().id == car->id());
    interactor->interact();
    showcase.run(0.2f);
    CHECK_FALSE(player->active());
    CHECK(controller->inputEnabled());

    InputFeeder feeder{showcase.input};
    const Vec3 start = car->worldPosition();
    for (int i = 0; i < kFramesPerSecond * 3; ++i) {
        frameWithKeys(showcase, feeder, {Key::W});
    }
    CHECK(glm::length(car->worldPosition() - start) > 8.0f);

    // Стоп и E: игрок выходит у левой двери.
    for (int i = 0; i < kFramesPerSecond * 4; ++i) {
        frameWithKeys(showcase, feeder, {Key::Space});
    }
    frameWithKeys(showcase, feeder, {Key::E});
    showcase.run(0.2f);
    CHECK(player->active());
    CHECK_FALSE(controller->inputEnabled());
    CHECK(glm::length(player->worldPosition() - car->worldPosition()) < 4.0f);
}

TEST_CASE("Showcase: on the vehicle quarter every vehicle stands on its wheels and a lap round the track is timed")
{
    Showcase showcase;
    startInArea(showcase, "Motor");
    showcase.run(2.0f);
    for (const char* name : {"Motor/Car", "Motor/Truck", "Motor/Motorcycle", "Motor/Tank"}) {
        INFO(name);
        auto* vehicle = findInLevel<Vehicle>(showcase, name);
        REQUIRE(vehicle);
        for (const VehicleWheel* wheel : vehicle->wheels()) {
            CHECK(wheel->isGrounded());
        }
        CHECK(static_cast<Node3D*>(vehicle->owner())->worldUp().y > 0.95f);
    }

    // Машина пересекает линию старта на восток дважды с перерывом больше
    // наименьшего круга: таймер показывает время круга.
    auto* car = findInLevel<Node3D>(showcase, "Motor/Car");
    auto* line = findInLevel<Node3D>(showcase, "Motor/Race Track/Start Line");
    REQUIRE(car);
    REQUIRE(line);
    Component& timer = scriptOf(*line, "LapTimer");
    auto* body = car->getComponent<RigidBody>();
    REQUIRE(body);
    const auto cross = [&] {
        const Vec3 before = line->worldPosition()
                            + Vec3(-8.0f, editor::vehicleRideHeight(editor::VehiclePreset::Car), 0.0f);
        car->setWorldPosition(before);
        car->transform().setRotationDegrees({0.0f, -90.0f, 0.0f});
        body->setVelocity({15.0f, 0.0f, 0.0f});
        showcase.run(1.5f);
    };
    cross();
    showcase.run(5.0f);
    cross();
    const MethodCallResult lap = callMethod(timer, "lastLap", {}, showcase.registry);
    REQUIRE(lap.value);
    CHECK(std::get<float>(*lap.value) > 5.0f);
}
