#pragma once

#include "yqlora/editor/ProjectManager.hpp"
#include "yqlora/project/Project.hpp"

#include <optional>
#include <string>

namespace yqlora::editor {

class EditorHost;
class Theme;

// Экран при запуске: список проектов, создание, добавление существующего,
// удаление. Занимает всё окно, пока проект не открыт. Только окна и поля
// ввода, сами действия - в ProjectManager.
class ProjectManagerPanel {
public:
    ProjectManagerPanel(ProjectManager& manager, const Theme& theme);

    // Возвращает проект, если в этом кадре его решили открыть.
    std::optional<Project> draw(const EditorHost& host);

private:
    void drawList();
    void drawCreateDialog(const EditorHost& host);
    void drawImportDialog(const EditorHost& host);
    // Архив проекта: где распаковать; проект после этого открывается.
    void drawArchiveDialog(const EditorHost& host);
    void drawRemoveDialog();
    // Проект старого формата: спросить, переводить ли его на текущий.
    void drawUpgradeDialog();
    // Проект нельзя открыть: объяснить почему.
    void drawCannotOpenDialog();
    void open(std::size_t row);

    ProjectManager& m_manager;
    const Theme& m_theme;
    int m_selected = -1;
    std::optional<Project> m_toOpen;

    // Диалоги. Флаг открывает окно в следующем кадре: ImGui требует открывать
    // всплывающее окно на том же уровне стека, где оно рисуется.
    bool m_openCreate = false;
    bool m_openImport = false;
    bool m_openArchive = false;
    bool m_openRemove = false;
    bool m_openUpgrade = false;
    bool m_openCannotOpen = false;
    // Проект, о котором спрашивает окно перевода или окно "нельзя открыть".
    ProjectManager::Row m_problemRow;
    std::string m_newName;
    std::string m_location;
    std::string m_importPath;
    std::string m_archivePath;
    bool m_deleteFolder = false;
    std::string m_error;
};

} // namespace yqlora::editor
