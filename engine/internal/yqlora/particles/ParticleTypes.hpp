#pragma once

namespace yqlora {

class TypeRegistry;

// ParticleSystem и ParticleEmitter. Типы сцены и физики (тяготение мира)
// должны быть уже зарегистрированы.
void registerParticleTypes(TypeRegistry& registry);

} // namespace yqlora
