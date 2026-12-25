#include "yqlora/audio/AudioListener.hpp"

#include "yqlora/audio/AudioWorld.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora {

void AudioListener::onEnterScene()
{
    if (AudioWorld* world = audioWorldOf(*this)) {
        world->add(*this);
    }
}

void AudioListener::onExitScene()
{
    if (AudioWorld* world = audioWorldOf(*this)) {
        world->remove(*this);
    }
}

} // namespace yqlora
