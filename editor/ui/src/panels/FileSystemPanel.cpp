#include "yqlora/editor/ui/panels/FileSystemPanel.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/editor/ProjectArchive.hpp"
#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/core/EditorHost.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"

#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/style/ResourceIcons.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"
#include "yqlora/editor/ui/widgets/DragDrop.hpp"
#include "yqlora/editor/ui/widgets/NameDialog.hpp"
#include "yqlora/editor/ui/widgets/PingFlash.hpp"

#include "yqlora/core/AppPaths.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/CodeEditor.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/EditorSettings.hpp"
#include "yqlora/editor/PrefabEditing.hpp"
#include "yqlora/editor/ResourceChoices.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/material/MaterialData.hpp"
#include "yqlora/platform/Platform.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/resource/ResourceDatabase.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/resource/ResourceLoader.hpp"
#include "yqlora/scene/Prefab.hpp"
#include "yqlora/shader/ShaderData.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cstdint>
#include <utility>

namespace yqlora::editor {

namespace {

// kind - вид ресурса файла (ResourceCache::kindOf).
const char* iconFor(const ProjectFiles::Entry& entry, bool open, std::string_view kind)
{
    if (entry.directory) {
        return open ? icons::kFolderOpen : icons::kFolder;
    }
    if (kind.empty() && Project::isSource(entry.path)) {
        return resourceIcon(kCppScriptKind);
    }

    return resourceIcon(kind);
}

constexpr const char* kNewResourcePopup = "##newResource";
constexpr const char* kRootMenuPopup = "##rootMenu";

// Кнопка с иконкой; текст - во всплывающей подсказке.
bool iconButton(const char* icon, const std::string& hint)
{
    const bool pressed = ImGui::Button(icon);
    ImGui::SetItemTooltip("%s", hint.c_str());

    return pressed;
}

} // namespace

void FileSystemPanel::draw(EditorContext& context)
{
    EditorSession& session = context.session;
    const SceneSerializer& serializer = context.serializer;
    if (!beginWindow(context) || !session.project()) {
        ImGui::End();

        return;
    }
    Project& project = *session.project();
    ProjectFiles files(project);

    // Перечитываем, когда открыли другой проект и когда панель получила фокус:
    // файлы могли поменять в проводнике.
    const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    // Файл ресурса мог появиться и не отсюда: копия материала из инспектора.
    const std::uint64_t filesRevision = project.resources().filesRevision();
    if (project.directory() != m_projectDirectory || (focused && !m_wasFocused) || filesRevision != m_filesRevision) {
        m_projectDirectory = project.directory();
        m_filesRevision = filesRevision;
        m_dirty = true;
    }
    m_wasFocused = focused;
    if (m_dirty) {
        m_root = files.scan();
        m_dirty = false;
    }
    if (const auto pinged = session.pings().takeResource()) {
        const auto path = project.resources().path(*pinged);
        m_pinged = path ? *pinged : 0;
        m_pingedFile = path ? *path : std::filesystem::path();
        m_pingedAt = ImGui::GetTime();
        m_scrollToPinged = path.has_value();
    }

    if (iconButton(icons::kAdd, tr("editor.files.newResource"))) {
        ImGui::OpenPopup(kNewResourcePopup);
    }
    if (ImGui::BeginPopup(kNewResourcePopup)) {
        drawNewResourceItems(files, targetFolder());
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    if (iconButton(icons::kImportArchive, tr("editor.files.importArchive"))) {
        m_importFolder = targetFolder();
    }
    ImGui::SameLine();
    if (iconButton(icons::kRefresh, tr("editor.files.refresh"))) {
        m_dirty = true;
    }
    ImGui::Separator();

    if (ImGui::BeginChild("files")) {
        for (const auto& entry : m_root.children) {
            drawEntry(entry, session, serializer, context.theme.colors());
        }
        if (m_root.children.empty()) {
            ImGui::TextDisabled("%s", tr("editor.files.empty").c_str());
        }
        // Узел из дерева, отпущенный под файлами, - префаб в корне проекта.
        const ImVec2 rest = ImGui::GetContentRegionAvail();
        if (ImGui::GetDragDropPayload() && rest.x > 0.0f && rest.y > 0.0f) {
            ImGui::InvisibleButton("##dropArea", rest);
            acceptBranchDrop(session, {});
        }
        // Щелчок мимо файлов снимает выделение: новый ресурс тогда создаётся
        // в корне проекта. Правый щелчок там же открывает меню создания.
        const bool emptyClicked = ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered();
        if (emptyClicked
            && (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right))) {
            clearSelection(session);
        }
        if (emptyClicked && ImGui::IsMouseReleased(ImGuiMouseButton_Right)) {
            ImGui::OpenPopup(kRootMenuPopup);
        }
        if (ImGui::BeginPopup(kRootMenuPopup)) {
            drawNewResourceItems(files, {});
            ImGui::Separator();
            const std::string label = std::string(icons::kImportArchive) + "  " + tr("editor.files.importArchive")
                                      + "...";
            if (ImGui::MenuItem(label.c_str())) {
                m_importFolder = std::filesystem::path();
            }
            ImGui::EndPopup();
        }
    }
    ImGui::EndChild();

    drawCreateDialog(session, serializer, context.theme.colors());
    drawRenameDialog(session, context.theme.colors());
    drawVariantDialog(session, context.theme.colors());
    drawMaterialDialog(session, context.theme.colors());
    drawBranchDialog(session, context.theme.colors());
    drawDeleteDialog(session);
    m_importDialog.draw(session);
    ImGui::End();
    handleArchiveRequests(context);

    if (m_openRequest) {
        context.openScene(*std::exchange(m_openRequest, std::nullopt));
    }
    if (m_codeRequest && session.project()) {
        const std::filesystem::path& directory = session.project()->directory();
        const CodeLocation location{.file = directory / *std::exchange(m_codeRequest, std::nullopt)};
        openInCodeEditor(context.settings.codeEditor, location, directory);
    }
}

void FileSystemPanel::drawNestedResources(ResourceId file, const std::filesystem::path& path, EditorSession& session)
{
    ResourceCache& cache = session.resources();
    for (const ResourceId id : nestedResources(file, path, cache)) {
        const std::string_view key = session.project()->resources().key(id);
        const std::string label = std::string(resourceIcon(cache.loadedKind(id))) + "  "
                                  + std::string(subresourceLocalKey(key));
        ImGui::PushID(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(id)));
        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen
                                   | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (id == session.selection().resource() || isMarked(id)) {
            flags |= ImGuiTreeNodeFlags_Selected;
        }
        ImGui::TreeNodeEx("##nested", flags, "%s", label.c_str());
        if (m_release.released(id) || ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            session.selection().selectResource(id);
            mark(id);
        }
        showIfPinged(id);
        dragResource(id, label);
        ImGui::PopID();
    }
}

std::uint64_t FileSystemPanel::rowKey(const std::filesystem::path& path)
{
    // Младший бит выставлен: ключ строки не бывает 0.
    return static_cast<std::uint64_t>(std::hash<std::string>{}(toGenericUtf8(path))) | 1U;
}

bool FileSystemPanel::isMarked(ResourceId id) const
{
    return id != 0 && std::ranges::find(m_marked, id) != m_marked.end();
}

void FileSystemPanel::mark(ResourceId id)
{
    if (id == 0) {
        return;
    }
    if (!ImGui::GetIO().KeyCtrl) {
        m_marked = {id};
    } else if (isMarked(id)) {
        std::erase(m_marked, id);
    } else {
        m_marked.push_back(id);
    }
}

void FileSystemPanel::dragResource(ResourceId id, const std::string& label)
{
    if (!isMarked(id) || m_marked.size() < 2) {
        resourceDragSource(id, label);

        return;
    }
    // Тянется вся отметка, сам файл первым: поле с одним ресурсом берёт его.
    std::vector<ResourceId> dragged{id};
    for (const ResourceId other : m_marked) {
        if (other != id) {
            dragged.push_back(other);
        }
    }
    resourceDragSource(dragged, label);
}

void FileSystemPanel::showIfPinged(ResourceId id)
{
    if (id == 0 || id != m_pinged) {
        return;
    }
    if (std::exchange(m_scrollToPinged, false)) {
        ImGui::SetScrollHereY();
    }
    if (!drawPingFlash(m_pingedAt)) {
        m_pinged = 0;
    }
}

bool FileSystemPanel::leadsToPinged(const ProjectFiles::Entry& entry) const
{
    if (!m_scrollToPinged || m_pingedFile.empty()) {
        return false;
    }
    if (!entry.directory) {
        // Модель раскрывается, если просили её вложенный ресурс.
        return entry.path == m_pingedFile;
    }
    const auto [end, rest] = std::ranges::mismatch(entry.path, m_pingedFile);

    return end == entry.path.end() && rest != m_pingedFile.end();
}

void FileSystemPanel::drawEntry(
    const ProjectFiles::Entry& entry,
    EditorSession& session,
    const SceneSerializer& serializer,
    const EditorColors& colors
)
{
    const bool selected = entry.path == m_selected;
    const bool openScene = entry.path == session.scenePath();
    const auto startupScenePath = session.project()->startupScenePath();
    const bool mainScene = startupScenePath && entry.path == *startupScenePath;

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick
                               | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (!entry.directory) {
        flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
    }
    if (selected) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }

    // Открытая сцена выделена цветом, чтобы было видно, что сейчас правится.
    if (openScene) {
        ImGui::PushStyleColor(ImGuiCol_Text, toImVec4(colors.selectionOutline));
    }
    const std::string id = toUtf8(entry.path);
    const std::string_view kind = entry.directory ? std::string_view() : session.resources().kindOf(entry.path);
    const ResourceId resource = entry.directory ? 0 : session.project()->resources().id(entry.path);
    // Файл с вложенными ресурсами (модель) раскрывается в них.
    const bool nested = !entry.directory && !session.resources().nestedKindsOf(entry.path).empty();
    if (nested) {
        flags &= ~(ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen);
    }
    if (resource != 0 && resource == session.selection().resource()) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }
    if (isMarked(resource)) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }
    if (leadsToPinged(entry)) {
        ImGui::SetNextItemOpen(true);
    }
    // Иконка папки зависит от того, раскрыта ли она, а это известно до отрисовки узла.
    const bool expanded = entry.directory && ImGui::TreeNodeGetOpen(ImGui::GetID(id.c_str()));
    const char* icon = iconFor(entry, expanded, kind);
    const bool open = ImGui::TreeNodeEx(id.c_str(), flags, "%s  %s", icon, entry.name.c_str());
    if (openScene) {
        ImGui::PopStyleColor();
    }
    if (entry.directory) {
        acceptBranchDrop(session, entry.path);
    }

    // Левой кнопкой - по отпусканию без перетаскивания, правой (меню) - сразу.
    if (m_release.released(rowKey(entry.path)) || ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        m_selected = entry.path;
        m_selectedIsDirectory = entry.directory;
        // Ресурс показывает инспектор; исходники и папки - не ресурсы.
        if (resource != 0) {
            session.selection().selectResource(resource);
        }
        // Ctrl добавляет файл к отметке: её тянут на поле-список разом.
        if (resource != 0) {
            mark(resource);
        } else if (!ImGui::GetIO().KeyCtrl) {
            m_marked.clear();
        }
    }
    showIfPinged(resource);
    // Любой ресурс тянется: модель - в сцену, текстура - на поле текстуры.
    dragResource(resource, std::string(icon) + "  " + entry.name);
    // Файл с вложенными ресурсами по двойному щелчку раскрывается, как папка.
    if (!entry.directory && !nested && ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        if (ProjectFiles::opensAsScene(entry.path)) {
            m_openRequest = entry.path;
        } else if (isCodeFile(entry.path)) {
            m_codeRequest = entry.path;
        } else {
            platform::openWithSystem(session.project()->directory() / entry.path);
        }
    }
    // Меню привязывается к последнему элементу, поэтому сразу после строки файла.
    drawContextMenu(entry, session);
    if (mainScene) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", icons::kMainScene);
        ImGui::SetItemTooltip("%s", tr("editor.files.mainScene").c_str());
    }

    if (entry.directory && open) {
        for (const auto& child : entry.children) {
            drawEntry(child, session, serializer, colors);
        }
        ImGui::TreePop();
    } else if (nested && open) {
        drawNestedResources(resource, entry.path, session);
        ImGui::TreePop();
    }
}

void FileSystemPanel::drawContextMenu(const ProjectFiles::Entry& entry, EditorSession& session)
{
    if (!ImGui::BeginPopupContextItem()) {
        return;
    }
    ProjectFiles files(*session.project());
    const auto mainScene = session.project()->startupScenePath();
    const auto item = [](const char* icon, const char* key) {
        const std::string label = std::string(icon) + "  " + tr(key);

        return ImGui::MenuItem(label.c_str());
    };

    if (entry.directory) {
        const std::string label = std::string(icons::kAdd) + "  " + tr("editor.files.newResource");
        if (ImGui::BeginMenu(label.c_str())) {
            drawNewResourceItems(files, entry.path);
            ImGui::EndMenu();
        }
        if (item(icons::kImportArchive, "editor.files.importArchiveMenu")) {
            m_importFolder = entry.path;
        }
        ImGui::Separator();
    } else if (ProjectFiles::isScene(entry.path)) {
        if (item(icons::kScene, "editor.files.open")) {
            m_openRequest = entry.path;
        }
        if (entry.path != mainScene && item(icons::kMainScene, "editor.files.setMain")) {
            session.settingsEditing().setStartupScene(entry.path);
        }
        ImGui::Separator();
    } else if (ProjectFiles::opensAsScene(entry.path)) {
        if (item(icons::kPrefab, "editor.files.open")) {
            m_openRequest = entry.path;
        }
    } else if (isCodeFile(entry.path)) {
        if (item(icons::kCodeFile, "editor.files.open")) {
            m_codeRequest = entry.path;
        }
        ImGui::Separator();
    }
    // Вариант - у префаба и у модели: их экземпляры ставятся в сцены.
    const std::string_view kind = entry.directory ? std::string_view() : session.resources().kindOf(entry.path);
    if (kinds::fitsKind(kind, Prefab::kResourceKind) && item(icons::kPrefab, "editor.files.createVariant")) {
        m_variantBase = session.project()->resources().id(entry.path);
        m_variantFolder = entry.path.parent_path();
        m_variantDialog.open(files.suggestName(
            *findNewResourceType(Prefab::kResourceKind),
            m_variantFolder,
            toUtf8(entry.path.stem()) + " " + tr("editor.files.variantSuffix")
        ));
    }
    // Материал с этим шейдером: настройки шейдера (размер солнца у неба)
    // живут в материале, и в поля ставится материал, а не шейдер.
    const bool shader = kinds::fitsKind(kind, ShaderData::kResourceKind);
    if (shader && item(resourceIcon(MaterialData::kResourceKind), "editor.files.createMaterial")) {
        m_materialShader = session.project()->resources().id(entry.path);
        m_materialFolder = entry.path.parent_path();
        m_materialDialog.open(files.suggestName(
            *findNewResourceType(MaterialData::kResourceKind),
            m_materialFolder,
            toUtf8(entry.path.stem())
        ));
    }
    if (!kind.empty() && (kinds::fitsKind(kind, Prefab::kResourceKind) || shader)) {
        ImGui::Separator();
    }
    if (!entry.directory && (ProjectFiles::isScene(entry.path) || ProjectFiles::opensAsScene(entry.path))
        && item(icons::kExportArchive, "editor.files.export")) {
        m_exportRequest = entry.path;
    }
    if (item(icons::kRename, "editor.files.rename")) {
        startRename(entry.path);
    }
    if (item(icons::kDelete, "editor.files.delete")) {
        m_deleting = entry.path;
        m_deleteRequested = true;
    }
    ImGui::EndPopup();
}

void FileSystemPanel::handleArchiveRequests(EditorContext& context)
{
    EditorSession& session = context.session;
    if (!session.project()) {
        return;
    }
    // Расширение для фильтра диалога - без точки.
    const std::string_view extension = kExportExtension.substr(1);
    const std::filesystem::path outside = session.project()->directory().parent_path();
    if (const auto path = std::exchange(m_exportRequest, std::nullopt)) {
        const std::filesystem::path start = outside / fromUtf8(toUtf8(path->stem()) + std::string(kExportExtension));
        const TypeRegistry& registry = context.registry;
        context.host.showSaveDialog(start, extension, [&session, &registry, source = *path](auto file) {
            if (!file || !session.project()) {
                return;
            }
            if (file->extension() != kExportExtension) {
                *file += kExportExtension;
            }
            const Project& project = *session.project();
            std::vector<std::string> errors;
            const auto manifest = resourceExport(
                session.resources(),
                project,
                registry,
                project.resources().id(source),
                errors
            );
            std::string error;
            if (manifest && writeExport(*file, project.directory(), *manifest, error)) {
                log::info("'{}' is exported to '{}'", toGenericUtf8(source), toUtf8(*file));

                return;
            }
            errors.push_back(error);
            for (const std::string& message : errors) {
                if (!message.empty()) {
                    log::error("Export of '{}': {}", toGenericUtf8(source), message);
                }
            }
        });
    }
    if (const auto folder = std::exchange(m_importFolder, std::nullopt)) {
        context.host.showFileDialog(
            outside,
            [this, &session, target = *folder](auto file) {
                if (file) {
                    m_importDialog.open(*file, target, session);
                }
            },
            extension
        );
    }
}

void FileSystemPanel::clearSelection(EditorSession& session)
{
    m_selected.clear();
    m_selectedIsDirectory = false;
    // Узлы сцены не трогаем: сбрасывается только выбранный в Файлах ресурс.
    if (session.selection().resource() != 0) {
        session.selection().selectResource(0);
    }
}

void FileSystemPanel::drawNewResourceItems(const ProjectFiles& files, const std::filesystem::path& folder)
{
    for (const NewResourceType& type : newResourceTypes()) {
        const std::string label = std::string(resourceIcon(type.kind)) + "  " + tr(type.labelKey) + "...";
        if (!ImGui::MenuItem(label.c_str())) {
            continue;
        }
        m_createType = &type;
        m_createFolder = folder;
        m_createDialog.open(files.suggestName(type, folder));
    }
}

void FileSystemPanel::drawCreateDialog(
    EditorSession& session,
    const SceneSerializer& serializer,
    const EditorColors& colors
)
{
    if (!m_createType) {
        return;
    }
    const NewResourceType& type = *m_createType;
    const bool script = type.className;
    const NameDialog::Text text{
        .title = tr(type.labelKey) + "###NewResource",
        .label = tr(script ? "editor.files.scriptName" : "editor.files.name"),
        .confirm = tr("editor.files.create"),
        .invalid = tr(script ? "editor.files.error.scriptName" : "editor.files.error.name"),
        .failed = tr("editor.files.error.exists"),
    };
    const auto valid = [&](std::string_view name) {
        return isValidResourceName(type, name);
    };
    const auto create = [&](const std::string& name) {
        ProjectFiles files(*session.project());
        const auto created = type.create(files, m_createFolder, name, {serializer, assetsDirectory()});
        if (!created) {
            return false;
        }
        m_selected = *created;
        m_selectedIsDirectory = type.extension.empty();
        m_dirty = true;

        return true;
    };
    m_createDialog.draw(text, valid, create, colors);
}

void FileSystemPanel::drawRenameDialog(EditorSession& session, const EditorColors& colors)
{
    const NameDialog::Text text{
        .title = tr("editor.files.rename") + "###RenameFile",
        .label = {},
        .confirm = tr("editor.files.rename"),
        .invalid = {},
        .failed = tr("editor.files.error.rename"),
    };
    // Имя проверяет само переименование: причин отказа много, ответ один.
    const auto valid = [](std::string_view) {
        return true;
    };
    const auto rename = [&](const std::string& name) {
        const auto renamed = ProjectFiles(*session.project()).rename(m_renaming, name);
        if (!renamed) {
            return false;
        }
        if (m_selected == m_renaming) {
            m_selected = *renamed;
        }
        m_dirty = true;

        return true;
    };
    m_renameDialog.draw(text, valid, rename, colors);
}

void FileSystemPanel::acceptBranchDrop(EditorSession& session, const std::filesystem::path& folder)
{
    const auto node = acceptNodeDrop();
    const Node* found = node ? session.findNode(*node) : nullptr;
    if (!found || session.playing()) {
        return;
    }
    m_branchNode = found->id();
    m_branchFolder = folder;
    ProjectFiles files(*session.project());
    m_branchDialog.open(files.suggestName(*findNewResourceType(Prefab::kResourceKind), folder, found->name()));
}

void FileSystemPanel::drawBranchDialog(EditorSession& session, const EditorColors& colors)
{
    const NewResourceType& type = *findNewResourceType(Prefab::kResourceKind);
    const NameDialog::Text text{
        .title = tr("editor.prefab.saveAsTitle") + "###BranchPrefab",
        .label = tr("editor.files.name"),
        .confirm = tr("editor.files.create"),
        .invalid = tr("editor.files.error.name"),
        .failed = tr("editor.files.error.exists"),
    };
    const auto valid = [&](std::string_view name) {
        return isValidResourceName(type, name);
    };
    const auto save = [&](const std::string& name) {
        Node* node = session.findNode(m_branchNode);
        if (!node || !session.prefabEditing().saveAsPrefab(*node, m_branchFolder, name)) {
            return false;
        }
        m_dirty = true;

        return true;
    };
    m_branchDialog.draw(text, valid, save, colors);
}

void FileSystemPanel::drawVariantDialog(EditorSession& session, const EditorColors& colors)
{
    const NewResourceType& type = *findNewResourceType(Prefab::kResourceKind);
    const NameDialog::Text text{
        .title = tr("editor.files.createVariant") + "###PrefabVariant",
        .label = tr("editor.files.name"),
        .confirm = tr("editor.files.create"),
        .invalid = tr("editor.files.error.name"),
        .failed = tr("editor.files.error.exists"),
    };
    const auto valid = [&](std::string_view name) {
        return isValidResourceName(type, name);
    };
    const auto create = [&](const std::string& name) {
        const auto created = ProjectFiles(*session.project()).createVariant(m_variantFolder, name, m_variantBase);
        if (!created) {
            return false;
        }
        m_selected = *created;
        m_selectedIsDirectory = false;
        m_dirty = true;

        return true;
    };
    m_variantDialog.draw(text, valid, create, colors);
}

void FileSystemPanel::drawMaterialDialog(EditorSession& session, const EditorColors& colors)
{
    const NewResourceType& type = *findNewResourceType(MaterialData::kResourceKind);
    const NameDialog::Text text{
        .title = tr("editor.files.createMaterial") + "###MaterialFromShader",
        .label = tr("editor.files.name"),
        .confirm = tr("editor.files.create"),
        .invalid = tr("editor.files.error.name"),
        .failed = tr("editor.files.error.exists"),
    };
    const auto valid = [&](std::string_view name) {
        return isValidResourceName(type, name);
    };
    const auto create = [&](const std::string& name) {
        Project& project = *session.project();
        MaterialData data;
        data.shader = m_materialShader;
        const auto created = ProjectFiles(project).createMaterial(m_materialFolder, name, data);
        if (!created) {
            return false;
        }
        m_selected = *created;
        m_selectedIsDirectory = false;
        m_dirty = true;
        // Сразу в инспекторе: дальше настраивают его поля.
        session.selection().selectResource(project.resources().id(*created));

        return true;
    };
    m_materialDialog.draw(text, valid, create, colors);
}

void FileSystemPanel::drawDeleteDialog(EditorSession& session)
{
    const std::string title = tr("editor.files.delete") + "###DeleteFile";
    if (m_deleteRequested) {
        ImGui::OpenPopup(title.c_str());
        m_deleteRequested = false;
    }
    if (!ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    ImGui::TextUnformatted(tr("editor.files.deleteQuestion").c_str());
    ImGui::TextDisabled("%s", toUtf8(m_deleting).c_str());
    ImGui::Separator();

    if (ImGui::Button(tr("editor.files.delete").c_str())) {
        ProjectFiles(*session.project()).remove(m_deleting);
        if (m_selected == m_deleting) {
            m_selected.clear();
            m_selectedIsDirectory = false;
        }
        m_dirty = true;
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("editor.common.cancel").c_str()) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

std::filesystem::path FileSystemPanel::targetFolder() const
{
    if (m_selected.empty()) {
        return {};
    }

    return m_selectedIsDirectory ? m_selected : m_selected.parent_path();
}

void FileSystemPanel::startRename(const std::filesystem::path& path)
{
    m_renaming = path;
    m_renameDialog.open(toUtf8(path.filename()));
}

} // namespace yqlora::editor
