#pragma once

namespace yqlora {

class TypeRegistry;

// AudioWorld, раздел Audio, AudioSource, AudioListener, ReverbZone,
// ReverbProbes и AmbientZone.
void registerAudioTypes(TypeRegistry& registry);

} // namespace yqlora
