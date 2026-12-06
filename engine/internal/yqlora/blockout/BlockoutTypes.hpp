#pragma once

namespace yqlora {

class TypeRegistry;

// BlockoutShape. Component и MeshRenderer должны быть уже зарегистрированы.
void registerBlockoutTypes(TypeRegistry& registry);

} // namespace yqlora
