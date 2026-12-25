#include "yqlora/animation/AnimationTypes.hpp"

#include "yqlora/animation/AnimationPlayer.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"

#include <string>

namespace yqlora {

void registerAnimationTypes(TypeRegistry& registry)
{
    registry.registerSystem<AnimationSystem>();
    registry.registerComponent<AnimationPlayer>()
        .category(std::string(categories::kAnimation))
        .property("animations", &AnimationPlayer::animations)
        .property("autoplay", &AnimationPlayer::autoplay)
        .property("speed", &AnimationPlayer::speed)
        .property("root", &AnimationPlayer::root)
        .property("unscaled", &AnimationPlayer::unscaled)
        .property("layers", &AnimationPlayer::layers)
        .event("onFinished", &AnimationPlayer::onFinished)
        .method("play", &AnimationPlayer::play, {{"animation"}})
        .method("crossFade", &AnimationPlayer::crossFade, {{"animation"}, {"seconds"}})
        .method("playLayer", &AnimationPlayer::playLayer, {{"layer"}, {"animation"}, {"seconds"}})
        .method("stopLayer", &AnimationPlayer::stopLayer, {{"layer"}, {"seconds"}})
        .method("setLayerWeight", &AnimationPlayer::setLayerWeight, {{"layer"}, {"weight"}})
        .method("stop", &AnimationPlayer::stop)
        .method("pause", &AnimationPlayer::pause)
        .method("resume", &AnimationPlayer::resume)
        .method("seek", &AnimationPlayer::seek, {{"seconds"}})
        .method("time", &AnimationPlayer::time)
        .method("length", &AnimationPlayer::length)
        .method("isPlaying", &AnimationPlayer::isPlaying)
        .method("isPaused", &AnimationPlayer::isPaused)
        .method("current", &AnimationPlayer::current);
}

} // namespace yqlora
