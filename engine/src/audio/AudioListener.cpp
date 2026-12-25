#include "yqlora/audio/AudioListener.hpp"

#include "yqlora/audio/AudioWorld.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora {

namespace {

AudioWorld* worldOf(const Component& component)
{
    Scene* scene = component.owner() ? component.owner()->scene() : nullptr;

    return scene ? scene->system<AudioWorld>() : nullptr;
}

} // namespace

void AudioListener::onEnterScene()
{
    if (AudioWorld* world = worldOf(*this)) {
        world->add(*this);
    }
}

void AudioListener::onExitScene()
{
    if (AudioWorld* world = worldOf(*this)) {
        world->remove(*this);
    }
}

} // namespace yqlora
