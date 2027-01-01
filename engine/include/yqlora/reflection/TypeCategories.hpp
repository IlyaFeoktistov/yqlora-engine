#pragma once

#include <string_view>

// Полки окна выбора типа (BasicTypeBuilder::category) и страницы руководства
// (BasicTypeBuilder::guide) у типов движка. Часть пути полки - ключ перевода
// category.<часть>; страница - файл docs/guide/<страница>.md.
namespace yqlora::categories {

inline constexpr char kSeparator = '/';

inline constexpr std::string_view kLogic = "Logic";
inline constexpr std::string_view kRendering = "Rendering";
inline constexpr std::string_view kEffects = "Effects";
inline constexpr std::string_view kAudio = "Audio";
inline constexpr std::string_view kAnimation = "Animation";
inline constexpr std::string_view kNavigation = "Navigation";
inline constexpr std::string_view kAi = "AI";
// Полки узлов деревьев поведения.
inline constexpr std::string_view kBehaviorComposites = "Composites";
inline constexpr std::string_view kBehaviorDecorators = "Decorators";
inline constexpr std::string_view kBehaviorLeaves = "Leaves";
inline constexpr std::string_view kCameras = "Cameras";
inline constexpr std::string_view kGameplay = "Gameplay";
inline constexpr std::string_view kBlockout = "Blockout";
inline constexpr std::string_view kSplines = "Splines";
inline constexpr std::string_view kTerrain = "Terrain";
inline constexpr std::string_view kInterface = "Interface";
inline constexpr std::string_view kPhysics = "Physics";
inline constexpr std::string_view kColliders = "Physics/Colliders";
inline constexpr std::string_view kJoints = "Physics/Joints";
// Скрипты игры: под ней - полки по папкам их исходников в проекте.
inline constexpr std::string_view kScripts = "Scripts";

} // namespace yqlora::categories

namespace yqlora::guides {

inline constexpr std::string_view kAnimation = "animation";
inline constexpr std::string_view kBlockout = "blockout";
inline constexpr std::string_view kCameras = "cameras";
inline constexpr std::string_view kCharacterIk = "character-ik";
inline constexpr std::string_view kCloth = "cloth";
inline constexpr std::string_view kDecals = "decals";
inline constexpr std::string_view kEnemyAi = "enemy-ai";
inline constexpr std::string_view kFireAndSmoke = "fire-and-smoke";
inline constexpr std::string_view kFirstScript = "first-script";
inline constexpr std::string_view kGameplay = "gameplay";
inline constexpr std::string_view kImportModel = "import-model";
inline constexpr std::string_view kNavigation = "navigation";
inline constexpr std::string_view kPhysics = "physics";
inline constexpr std::string_view kPrefabs = "prefabs";
inline constexpr std::string_view kShaderMaterialSky = "shader-material-sky";
inline constexpr std::string_view kSplines = "splines";
inline constexpr std::string_view kUi = "ui";
inline constexpr std::string_view kWind = "wind";

} // namespace yqlora::guides
