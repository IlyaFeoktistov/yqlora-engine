#pragma once

#include "yqlora/editor/ArchiveImport.hpp"
#include "yqlora/editor/ProjectArchive.hpp"

#include <filesystem>
#include <memory>
#include <optional>

namespace yqlora::editor {

class EditorSession;

// Окно перед импортом архива сцены или префаба: что добавится, что
// пропустится, у чего будет новый ID или новое имя. "Импортировать" пишет
// файлы по плану.
class ImportArchiveDialog {
public:
    // Архив file в папку folder (путь от папки проекта). Если архив не
    // открылся или это архив проекта - причина в лог, окно не открывается.
    void open(const std::filesystem::path& file, const std::filesystem::path& folder, EditorSession& session);
    void draw(EditorSession& session);

private:
    std::unique_ptr<ExportArchive> m_archive;
    std::optional<ImportPlan> m_plan;
    bool m_openRequested = false;
};

} // namespace yqlora::editor
