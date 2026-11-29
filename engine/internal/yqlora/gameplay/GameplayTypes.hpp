#pragma once

namespace yqlora {

class TypeRegistry;

// Готовые компоненты игры. Типы физики, рендера и камер должны быть уже
// зарегистрированы.
void registerGameplayTypes(TypeRegistry& registry);

} // namespace yqlora
