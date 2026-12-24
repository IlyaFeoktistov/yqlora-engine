#pragma once

#include "yqlora/resource/ResourceId.hpp"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace yqlora {
class Project;
} // namespace yqlora

namespace yqlora::editor {

class ExportArchive;

// Что импорт сделает с одним файлом архива.
struct ImportItem {
    // Путь в архиве и путь в проекте (от его папки).
    std::filesystem::path source;
    std::filesystem::path target;
    // ID ресурса в архиве и в проекте после импорта; 0 у файлов без ID (скрипты).
    ResourceId archiveId = 0;
    ResourceId id = 0;
    // Тот же файл уже есть на этом месте: не пишется.
    bool skipped = false;
    // ID был занят другим файлом проекта: у ресурса (или вложенного) новый ID,
    // ссылки на него в импортируемых файлах переписаны.
    bool newId = false;
    // На этом месте лежит другой файл: импортируемый получает свободное имя.
    bool renamed = false;
};

// План импорта архива сцены или префаба (ExportKind::Resources) в папку
// проекта: его показывает окно перед импортом.
struct ImportPlan {
    std::filesystem::path folder;
    std::vector<ImportItem> items;
    // ID архива -> ID в проекте, где они разные: ими переписываются ссылки.
    std::map<ResourceId, ResourceId> remap;
};

// Ключ перевода того, что импорт сделает с файлом: строка окна импорта.
const char* importStatusKey(const ImportItem& item);

// План импорта archive в папку folder проекта (путь от его папки). ID
// сохраняются; ID, уже занятый другим файлом, получает новое значение.
// Файл, который на своём месте уже лежит с тем же содержимым (после замены
// ID), пропускается, поэтому повторный импорт ничего не меняет. nullopt с
// причиной в error, если это архив проекта, а не сцены.
std::optional<ImportPlan> planImport(
    const ExportArchive& archive,
    const Project& project,
    const std::filesystem::path& folder,
    std::string& error
);

// Пишет файлы и .meta по плану с переписанными ссылками. Ресурсы проекта
// после этого надо обойти заново (EditorSession::refreshResources). false с
// причиной в error, если файл не записался.
bool applyImport(const ExportArchive& archive, const ImportPlan& plan, const Project& project, std::string& error);

// Распаковывает архив проекта (ExportKind::Project) в папку directory,
// которой ещё нет или которая пуста: файлы и .meta как есть. false с причиной.
bool extractProject(const ExportArchive& archive, const std::filesystem::path& directory, std::string& error);

} // namespace yqlora::editor
