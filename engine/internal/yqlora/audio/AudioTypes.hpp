#pragma once

namespace yqlora {

class TypeRegistry;

// AudioWorld, раздел Audio, AudioSource, AudioListener, ReverbZone,
// AcousticProbes и AmbientZone.
void registerAudioTypes(TypeRegistry& registry);

} // namespace yqlora
