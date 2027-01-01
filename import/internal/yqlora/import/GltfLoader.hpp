#pragma once

#include "yqlora/import/ImportExport.hpp"

#include "yqlora/resource/SourceFormats.hpp"

namespace yqlora {

// Ключи настроек импорта glTF. Не члены GltfLoader: статическое поле
// класса, экспортированного из DLL, MinGW ищет в самой DLL, а константа
// там не экспортирована, и редактор не линкуется.
namespace gltf_import {

inline constexpr const char* kScaleSetting = "scale";
// Цикл анимаций модели по имени анимации: {"Jump": "None"}. Чего нет -
// Loop: анимации персонажей обычно идут по кругу.
inline constexpr const char* kAnimationLoopsSetting = "animationLoops";
inline constexpr float kDefaultScale = 1.0f;

} // namespace gltf_import

// glTF 2.0 (.gltf с внешними или встроенными буферами, .glb). Ресурс файла -
// ModelData (дерево узлов), вложенные - MeshData по мешу файла (примитив -
// подмеш со своим материалом файла), материалы и их текстуры (см.
// GltfMaterials). Файл, который требует неподдерживаемых расширений
// (extensionsRequired), не читается. Данные читаются через аксессоры cgltf,
// поэтому годятся любые раскладки буферов. Только треугольники: примитив
// другого режима пропускается с сообщением в логе.
//
// Настройки импорта: "scale" (число, по умолчанию 1) умножает положения
// вершин и узлов; "lods" - уровни детализации мешей (ModelLods.hpp). Меши
// упорядочиваются под видеокарту (optimizeMesh), уровни строятся
// упрощением или берутся из узлов _LODn файла.
class YQLORA_IMPORT_API GltfLoader final : public SourceLoader {
public:
    GltfLoader();

    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
