#pragma once

namespace yqlora {

class TypeRegistry;

// CameraSystem, риги и режиссёр. Типы сцены и рендера (Camera3D) должны быть
// уже зарегистрированы.
void registerCameraTypes(TypeRegistry& registry);

} // namespace yqlora
