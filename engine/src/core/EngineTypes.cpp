#include "yqlora/core/EngineTypes.hpp"

#include "yqlora/ai/AiTypes.hpp"
#include "yqlora/animation/AnimationTypes.hpp"
#include "yqlora/audio/AudioTypes.hpp"
#include "yqlora/blockout/BlockoutTypes.hpp"
#include "yqlora/camera/CameraTypes.hpp"
#include "yqlora/debug/DebugTypes.hpp"
#include "yqlora/gameplay/GameplayTypes.hpp"
#include "yqlora/input/InputTypes.hpp"
#include "yqlora/navigation/NavigationTypes.hpp"
#include "yqlora/particles/ParticleTypes.hpp"
#include "yqlora/physics/PhysicsTypes.hpp"
#include "yqlora/project/ProjectTypes.hpp"
#include "yqlora/render/RenderTypes.hpp"
#include "yqlora/scene/SceneTypes.hpp"
#include "yqlora/scripting/ScriptingTypes.hpp"
#include "yqlora/splines/SplineTypes.hpp"
#include "yqlora/terrain/TerrainTypes.hpp"
#include "yqlora/ui/UiTypes.hpp"
#include "yqlora/wind/WindTypes.hpp"

namespace yqlora {

void registerEngineTypes(TypeRegistry& registry)
{
    // Первыми: корень разделов настроек нужен разделам подсистем.
    registerProjectTypes(registry);
    registerSceneTypes(registry);
    registerInputTypes(registry);
    registerDebugTypes(registry);
    registerRenderTypes(registry);
    registerBlockoutTypes(registry);
    registerSplineTypes(registry);
    registerPhysicsTypes(registry);
    // Коллайдер ландшафта - после базового Collider.
    registerTerrainTypes(registry);
    registerCameraTypes(registry);
    registerWindTypes(registry);
    registerParticleTypes(registry);
    registerAudioTypes(registry);
    registerAnimationTypes(registry);
    registerNavigationTypes(registry);
    registerAiTypes(registry);
    registerGameplayTypes(registry);
    registerUiTypes(registry);
    registerScriptingTypes(registry);
}

} // namespace yqlora
