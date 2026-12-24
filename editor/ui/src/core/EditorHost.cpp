#include "yqlora/editor/ui/core/EditorHost.hpp"

#include "yqlora/core/Application.hpp"

namespace yqlora::editor {

Renderer& EditorHost::renderer() const
{
    return m_app.renderer();
}

const Input& EditorHost::input() const
{
    return m_app.input();
}

Language& EditorHost::language() const
{
    return m_app.language();
}

void EditorHost::showFolderDialog(
    const std::filesystem::path& start,
    std::function<void(std::optional<std::filesystem::path>)> callback
) const
{
    m_app.showFolderDialog(start, std::move(callback));
}

void EditorHost::showFileDialog(
    const std::filesystem::path& start,
    std::function<void(std::optional<std::filesystem::path>)> callback,
    std::string_view extension
) const
{
    m_app.showFileDialog(start, std::move(callback), extension);
}

void EditorHost::showSaveDialog(
    const std::filesystem::path& start,
    std::string_view extension,
    std::function<void(std::optional<std::filesystem::path>)> callback
) const
{
    m_app.showSaveDialog(start, extension, std::move(callback));
}

} // namespace yqlora::editor
