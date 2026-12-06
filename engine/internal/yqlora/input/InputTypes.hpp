#pragma once

namespace yqlora {

class TypeRegistry;

// Раздел Input настроек проекта и InputContext. Корень разделов и Component
// должны быть уже зарегистрированы.
void registerInputTypes(TypeRegistry& registry);

} // namespace yqlora
