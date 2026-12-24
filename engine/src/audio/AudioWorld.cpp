#include "yqlora/audio/AudioWorld.hpp"

#include "yqlora/scene/Scene.hpp"

namespace yqlora {

AudioWorld::AudioWorld(Scene& scene)
    : SceneSystem(scene)
{
}

AudioWorld::~AudioWorld() = default;

bool AudioWorld::audible() const
{
    return scene().playing();
}

} // namespace yqlora
