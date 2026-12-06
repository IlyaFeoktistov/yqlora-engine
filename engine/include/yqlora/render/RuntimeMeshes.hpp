#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"

namespace yqlora {

class EngineServices;
struct MeshData;

// Меши, которые код строит во время работы: фигуры блокаута, куски
// ландшафта, процедурные меши игры. Они живут в загруженных ресурсах
// служб, но не в проекте и не в файлах; рисует такой меш
// MeshRenderer::setRuntimeMesh, сталкивается с ним MeshCollider с source
// Renderer. Ссылку на меш из кода не сохраняют в свойства: в другом
// запуске её не будет.

// Новый меш; его ссылка годится, пока его не удалят.
YQLORA_API ResourceRef addRuntimeMesh(const EngineServices& services, MeshData mesh);
// Заменяет данные: рендер и физика перестраивают свои копии один раз.
// false, если такого меша из кода нет.
YQLORA_API bool updateRuntimeMesh(const EngineServices& services, ResourceRef mesh, MeshData data);
YQLORA_API bool removeRuntimeMesh(const EngineServices& services, ResourceRef mesh);

} // namespace yqlora
