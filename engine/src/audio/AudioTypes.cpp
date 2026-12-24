#include "yqlora/audio/AudioTypes.hpp"

#include "yqlora/audio/AudioWorld.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"

namespace yqlora {

void registerAudioTypes(TypeRegistry& registry)
{
    registry.registerSystem<AudioWorld>();
}

} // namespace yqlora
