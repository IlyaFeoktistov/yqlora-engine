#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/import/MeshOptimize.hpp"
#include "yqlora/model/ModelData.hpp"

#include <nlohmann/json.hpp>

#include <span>
#include <vector>

namespace yqlora {

// Настройка импорта модели с уровнями детализации: список {"keep": доля,
// "screenSize": порог}; screenSize можно не писать (по ошибке). Ключа нет -
// defaultLodSettings, пустой список - без уровней.
inline constexpr const char* kLodsSetting = "lods";

YQLORA_IMPORT_API std::vector<LodSetting> readLodSettings(const nlohmann::json& import);

// Пишет уровни в настройки импорта; уровни по умолчанию - убирает ключ.
YQLORA_IMPORT_API void writeLodSettings(nlohmann::json& import, std::span<const LodSetting> levels);

// Суффикс имени узла с уровнем из файла: "Rock_LOD1" - уровень 1 узла
// "Rock" (или "Rock_LOD0").
inline constexpr std::string_view kLodNodeSuffix = "_LOD";

// Уровни, сделанные в файле: меш узла Name_LODn (n >= 1) становится
// уровнем n меша узла Name или Name_LOD0, сами узлы уровней уходят из
// дерева модели. Порог уровня n - screenSize настройки n, если задан, иначе
// половина порога прошлого (у первого - половина экрана). Меш узла уровня
// считается в осях меша основного узла. Возвращает по мешу, получил ли он
// уровни из файла: такие меши не упрощаются.
YQLORA_IMPORT_API std::vector<bool> attachFileLods(
    ModelData& model,
    std::vector<MeshData>& meshes,
    std::span<const LodSetting> levels
);

} // namespace yqlora
