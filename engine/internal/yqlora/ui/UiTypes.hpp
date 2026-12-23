#pragma once

namespace yqlora {

class TypeRegistry;

// Интерфейс игрока: UiSystem, холсты, элементы и контейнеры. Типы сцены
// должны быть уже зарегистрированы.
void registerUiTypes(TypeRegistry& registry);

} // namespace yqlora
