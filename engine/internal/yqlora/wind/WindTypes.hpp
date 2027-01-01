#pragma once

namespace yqlora {

class TypeRegistry;

// WindSystem и WindZone. Типы сцены должны быть уже зарегистрированы.
void registerWindTypes(TypeRegistry& registry);

} // namespace yqlora
