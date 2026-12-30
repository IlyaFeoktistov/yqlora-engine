#include "yqlora/editor/ProjectFiles.hpp"

#include "yqlora/ai/BehaviorTreeFile.hpp"
#include "yqlora/animation/AnimationFile.hpp"
#include "yqlora/editor/BehaviorEditing.hpp"
#include "yqlora/i18n/GameLanguage.hpp"
#include "yqlora/i18n/TranslationFile.hpp"
#include "yqlora/particles/ParticleEffectFile.hpp"
#include "yqlora/render/ImpostorData.hpp"

#include "yqlora/ui/ThemeFile.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/JsonFile.hpp"
#include "yqlora/core/JsonId.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/NewScene.hpp"
#include "yqlora/editor/ProjectSetup.hpp"
#include "yqlora/foliage/FoliageFile.hpp"
#include "yqlora/import/TerrainFileWriter.hpp"
#include "yqlora/material/MaterialFile.hpp"
#include "yqlora/noise/NoiseFile.hpp"
#include "yqlora/noise/NoiseTexture.hpp"
#include "yqlora/physics/PhysicsMaterialFile.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/BuiltinResourceTable.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/resource/ResourceDatabase.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/ObjectId.hpp"
#include "yqlora/scene/Prefab.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/SceneBranches.hpp"
#include "yqlora/scene/SceneFileKeys.hpp"
#include "yqlora/scene/SceneSerializer.hpp"
#include "yqlora/shader/ShaderData.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainLayerFile.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <utility>

namespace yqlora::editor {

namespace {

namespace fs = std::filesystem;

constexpr const char* kTemplatesFolder = "templates";
constexpr const char* kCppScriptTemplate = "cpp-script";
constexpr const char* kShaderTemplate = "shader/Shader.yshader";
constexpr const char* kSkyShaderTemplate = "sky/Sky.yshader";
constexpr const char* kParticleShaderTemplate = "particle/Particle.yshader";
constexpr const char* kPostShaderTemplate = "post/PostEffect.yshader";
constexpr const char* kDecalShaderTemplate = "decal/Decal.yshader";
constexpr const char* kTerrainShaderTemplate = "terrain/Terrain.yshader";
// Шаблоны меню по значениям UiTemplate.
constexpr std::array<const char*, 3> kUiTemplates{
    "ui/Main Menu.yprefab",
    "ui/Pause Menu.yprefab",
    "ui/Settings Menu.yprefab",
};
// Файлы шаблона и метка имени класса в них; так же их читает tests/sdk/BuildTemplate.cmake.
constexpr const char* kTemplateFileName = "Script";
constexpr std::array<std::string_view, 2> kScriptExtensions{".hpp", ".cpp"};
constexpr std::string_view kNamePlaceholder = "$SCRIPT_NAME$";
constexpr std::size_t kMaxScriptNameLength = 64;

// "New Scene 2", "New Scene 3"...: первая копия имени получает номер 2.
constexpr int kFirstDuplicateNumber = 2;

// Файл, по которому видно, что имя name вида type занято.
std::string occupiedFileName(const NewResourceType& type, std::string_view name)
{
    return std::string(name) + std::string(type.extension);
}

const NewResourceType kNewResourceTypes[] = {
    {kFolderKind,
     "editor.files.newFolder",
     "New Folder",
     {},
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         return files.createFolder(folder, name);
     }},
    {SceneSerializer::kResourceKind,
     "editor.files.newScene",
     "New Scene",
     SceneSerializer::fileExtension(),
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext& context) {
         return files.createScene(folder, name, context.serializer);
     }},
    {Prefab::kResourceKind,
     "editor.files.newPrefab",
     "New Prefab",
     kPrefabFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext& context) {
         return files.createPrefab(folder, name, context.serializer);
     }},
    {kCppScriptKind,
     "editor.files.newCppScript",
     "NewScript",
     kScriptExtensions.back(),
     true,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext& context) {
         return files.createScript(folder, name, cppScriptTemplateDirectory(context.assets));
     }},
    {ShaderData::kResourceKind,
     "editor.files.newShader",
     "New Shader",
     kShaderFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext& context) {
         return files.createShader(folder, name, shaderTemplateFile(context.assets, ShaderKind::Surface));
     }},
    {kSkyShaderKind,
     "editor.files.newSkyShader",
     "New Sky",
     kShaderFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext& context) {
         return files.createShader(folder, name, shaderTemplateFile(context.assets, ShaderKind::Sky));
     }},
    {kParticleShaderKind,
     "editor.files.newParticleShader",
     "New Particle Shader",
     kShaderFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext& context) {
         return files.createShader(folder, name, shaderTemplateFile(context.assets, ShaderKind::Particle));
     }},
    {kPostShaderKind,
     "editor.files.newPostShader",
     "New Post Effect",
     kShaderFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext& context) {
         return files.createShader(folder, name, shaderTemplateFile(context.assets, ShaderKind::Post));
     }},
    {kDecalShaderKind,
     "editor.files.newDecalShader",
     "New Decal Shader",
     kShaderFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext& context) {
         return files.createShader(folder, name, shaderTemplateFile(context.assets, ShaderKind::Decal));
     }},
    {kTerrainShaderKind,
     "editor.files.newTerrainShader",
     "New Terrain Shader",
     kShaderFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext& context) {
         return files.createShader(folder, name, shaderTemplateFile(context.assets, ShaderKind::Terrain));
     }},
    {kMainMenuKind,
     "editor.files.newMainMenu",
     "Main Menu",
     kPrefabFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext& context) {
         return files.createPrefabFromTemplate(folder, name, uiTemplateFile(context.assets, UiTemplate::MainMenu));
     }},
    {kPauseMenuKind,
     "editor.files.newPauseMenu",
     "Pause Menu",
     kPrefabFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext& context) {
         return files.createPrefabFromTemplate(folder, name, uiTemplateFile(context.assets, UiTemplate::PauseMenu));
     }},
    {kSettingsMenuKind,
     "editor.files.newSettingsMenu",
     "Settings Menu",
     kPrefabFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext& context) {
         return files.createPrefabFromTemplate(folder, name, uiTemplateFile(context.assets, UiTemplate::SettingsMenu));
     }},
    {MaterialData::kResourceKind,
     "editor.files.newMaterial",
     "New Material",
     kMaterialFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         return files.createMaterial(folder, name, MaterialData{});
     }},
    {kDecalMaterialKind,
     "editor.files.newDecalMaterial",
     "New Decal Material",
     kMaterialFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         const BuiltinResourceEntry* decal = findBuiltinResource(builtin::kDefaultDecalMaterial);
         const auto data = std::static_pointer_cast<const MaterialData>(decal->make());

         return files.createMaterial(folder, name, *data);
     }},
    {kTerrainMaterialKind,
     "editor.files.newTerrainMaterial",
     "New Terrain Material",
     kMaterialFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         const BuiltinResourceEntry* terrain = findBuiltinResource(builtin::kDefaultTerrainMaterial);
         const auto data = std::static_pointer_cast<const MaterialData>(terrain->make());

         return files.createMaterial(folder, name, *data);
     }},
    {PhysicsMaterialData::kResourceKind,
     "editor.files.newPhysicsMaterial",
     "New Physics Material",
     kPhysicsMaterialFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         return files.createPhysicsMaterial(folder, name, PhysicsMaterialData{});
     }},
    {TerrainLayerData::kResourceKind,
     "editor.files.newTerrainLayer",
     "New Terrain Layer",
     kTerrainLayerFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         return files.createTerrainLayer(folder, name, TerrainLayerData{});
     }},
    {TerrainData::kResourceKind,
     "editor.files.newTerrain",
     "New Terrain",
     kTerrainFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         return files.createTerrain(folder, name, makeTerrain(TerrainSettings{}));
     }},
    {FoliageData::kResourceKind,
     "editor.files.newFoliage",
     "New Foliage",
     kFoliageFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         return files.createFoliage(folder, name, FoliageData{});
     }},
    {NoiseData::kResourceKind,
     "editor.files.newNoise",
     "New Noise",
     kNoiseFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         return files.createNoise(folder, name, NoiseSettings{});
     }},
    {kNoiseTextureKind,
     "editor.files.newNoiseTexture",
     "New Noise Texture",
     kNoiseTextureFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         return files.createNoiseTexture(folder, name, NoiseTextureSettings{});
     }},
    {ThemeData::kResourceKind,
     "editor.files.newTheme",
     "New Theme",
     kThemeFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         return files.createTheme(folder, name, ThemeData{});
     }},
    {ParticleEffectData::kResourceKind,
     "editor.files.newParticleEffect",
     "New Particles",
     kParticleEffectFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         return files.createParticleEffect(folder, name, newParticleEffect());
     }},
    {BehaviorTreeData::kResourceKind,
     "editor.files.newBehaviorTree",
     "New Behaviour Tree",
     kBehaviorTreeFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext& context) {
         return files.createBehaviorTree(folder, name, newBehaviorTree(context.serializer.registry()));
     }},
    {AnimationData::kResourceKind,
     "editor.files.newAnimation",
     "New Animation",
     kAnimationFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         return files.createAnimation(folder, name, AnimationData{});
     }},
    {TranslationData::kResourceKind,
     "editor.files.newTranslation",
     "New Translation",
     kTranslationFileExtension,
     false,
     [](ProjectFiles& files, const fs::path& folder, std::string_view name, const NewResourceContext&) {
         return files.createTranslation(
             folder,
             name,
             TranslationData{.language = std::string(GameLanguage::kEnglish), .texts = {}}
         );
     }},
};

// Файл, который живёт при другом и в Файлах не показывается: импостеры
// модели (oak.glb.yimpostor у oak.glb). Он переезжает и удаляется вместе с
// ним.
fs::path companionOf(const fs::path& path)
{
    return fromUtf8(toGenericUtf8(path) + std::string(kImpostorFileExtension));
}

void scanDirectory(const fs::path& root, const fs::path& relative, ProjectFiles::Entry& out)
{
    std::error_code ec;
    for (const fs::directory_entry& item : fs::directory_iterator(root / relative, ec)) {
        const std::string name = toUtf8(item.path().filename());
        if (name.empty() || name.front() == '.' || item.path().extension() == ResourceDatabase::metaExtension()
            || item.path().extension() == kImpostorFileExtension
            || (relative.empty()
                && std::ranges::find(Project::reservedNames(), name) != Project::reservedNames().end())) {
            continue;
        }
        ProjectFiles::Entry entry;
        entry.name = name;
        entry.path = relative / item.path().filename();
        entry.directory = item.is_directory(ec);
        if (entry.directory) {
            scanDirectory(root, entry.path, entry);
        }
        out.children.push_back(std::move(entry));
    }
    std::ranges::sort(out.children, [](const ProjectFiles::Entry& a, const ProjectFiles::Entry& b) {
        if (a.directory != b.directory) {
            return a.directory;
        }

        return a.name < b.name;
    });
}

} // namespace

std::span<const NewResourceType> newResourceTypes()
{
    return kNewResourceTypes;
}

const NewResourceType* findNewResourceType(std::string_view kind)
{
    const auto found = std::ranges::find(kNewResourceTypes, kind, &NewResourceType::kind);

    return found != std::end(kNewResourceTypes) ? &*found : nullptr;
}

fs::path cppScriptTemplateDirectory(const fs::path& assets)
{
    return assets / kTemplatesFolder / kCppScriptTemplate;
}

fs::path shaderTemplateFile(const fs::path& assets, ShaderKind kind)
{
    switch (kind) {
    case ShaderKind::Sky: return assets / kTemplatesFolder / kSkyShaderTemplate;
    case ShaderKind::Particle: return assets / kTemplatesFolder / kParticleShaderTemplate;
    case ShaderKind::Post: return assets / kTemplatesFolder / kPostShaderTemplate;
    case ShaderKind::Decal: return assets / kTemplatesFolder / kDecalShaderTemplate;
    case ShaderKind::Terrain: return assets / kTemplatesFolder / kTerrainShaderTemplate;
    case ShaderKind::Surface: break;
    }

    return assets / kTemplatesFolder / kShaderTemplate;
}

fs::path uiTemplateFile(const fs::path& assets, UiTemplate kind)
{
    return assets / kTemplatesFolder / fromUtf8(kUiTemplates.at(static_cast<std::size_t>(kind)));
}

std::optional<fs::path> ProjectFiles::createPrefabFromTemplate(
    const fs::path& folder,
    std::string_view name,
    const fs::path& templateFile
)
{
    const auto document = readJsonFile(templateFile);
    const auto root = document ? SceneBranches::rootOfFile(*document) : std::nullopt;
    if (!root) {
        log::error("Cannot create '{}': the template '{}' is not readable", name, toUtf8(templateFile));

        return std::nullopt;
    }

    return createPrefab(folder, name, *root);
}

bool isValidScriptName(std::string_view name)
{
    const auto isLatin = [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    };
    if (name.empty() || name.size() > kMaxScriptNameLength || !isLatin(name.front())) {
        return false;
    }

    return std::ranges::all_of(name, [&](char c) {
        return isLatin(c) || (c >= '0' && c <= '9');
    });
}

bool isValidResourceName(const NewResourceType& type, std::string_view name)
{
    return type.className ? isValidScriptName(name) : isValidFileName(occupiedFileName(type, name));
}

ProjectFiles::ProjectFiles(Project& project)
    : m_project(project)
{
}

ProjectFiles::Entry ProjectFiles::scan() const
{
    Entry root;
    root.name = m_project.name();
    root.directory = true;
    scanDirectory(m_project.directory(), {}, root);

    return root;
}

bool ProjectFiles::isScene(const fs::path& path)
{
    return path.extension() == SceneSerializer::fileExtension();
}

bool ProjectFiles::opensAsScene(const fs::path& path)
{
    return isScene(path) || path.extension() == kPrefabFileExtension;
}

bool ProjectFiles::canModify(const fs::path& path) const
{
    const fs::path normal = path.lexically_normal();
    if (normal.empty() || normal == "." || normal.is_absolute()) {
        return false;
    }
    // ".." в начале - путь выходит из папки проекта. Файл проекта и
    // настройки правит не панель файлов.
    const auto first = *normal.begin();
    const bool reserved = std::ranges::find(Project::reservedNames(), toUtf8(first)) != Project::reservedNames().end();

    return first != ".." && !reserved && !m_project.directory().empty();
}

std::string ProjectFiles::suggestName(const NewResourceType& type, const fs::path& folder) const
{
    return suggestName(type, folder, type.defaultName);
}

std::string ProjectFiles::suggestName(const NewResourceType& type, const fs::path& folder, std::string_view base) const
{
    // У скрипта имя - имя класса, пробел в нём недопустим.
    const std::string separator = type.className ? "" : " ";
    const fs::path directory = m_project.directory() / folder;
    std::error_code ec;
    std::string name(base);
    for (int i = kFirstDuplicateNumber; fs::exists(directory / fromUtf8(occupiedFileName(type, name)), ec); ++i) {
        name = std::string(base) + separator + std::to_string(i);
    }

    return name;
}

std::optional<fs::path> ProjectFiles::createScene(
    const fs::path& folder,
    std::string_view name,
    const SceneSerializer& serializer
)
{
    const NewResourceType& type = *findNewResourceType(SceneSerializer::kResourceKind);
    const fs::path relative = folder / fromUtf8(occupiedFileName(type, name));
    if (!isValidResourceName(type, name) || !canModify(relative)) {
        return std::nullopt;
    }
    const fs::path file = m_project.directory() / relative;
    std::error_code ec;
    if (fs::exists(file, ec)) {
        return std::nullopt;
    }
    Scene scene(EngineServices::none());
    buildNewScene(scene, std::string(name));
    if (!serializer.save(scene, file)) {
        return std::nullopt;
    }
    m_project.resources().add(relative);

    return relative;
}

std::optional<fs::path> ProjectFiles::createPrefab(
    const fs::path& folder,
    std::string_view name,
    const SceneSerializer& serializer
)
{
    // Префаб - тот же файл, что сцена: дерево с корнем, здесь пустой Node3D.
    const Node3D root{std::string(name)};

    return createPrefab(folder, name, SceneBranches::write(serializer.registry(), root));
}

std::optional<fs::path> ProjectFiles::createPrefab(
    const fs::path& folder,
    std::string_view name,
    const nlohmann::json& root
)
{
    const NewResourceType& type = *findNewResourceType(Prefab::kResourceKind);
    const fs::path relative = folder / fromUtf8(occupiedFileName(type, name));
    std::error_code ec;
    if (!isValidResourceName(type, name) || !canModify(relative) || fs::exists(m_project.directory() / relative, ec)) {
        return std::nullopt;
    }
    if (!writeJsonFile(m_project.directory() / relative, SceneBranches::fileOf(root))) {
        return std::nullopt;
    }
    m_project.resources().add(relative);

    return relative;
}

std::optional<fs::path> ProjectFiles::createVariant(const fs::path& folder, std::string_view name, ResourceId base)
{
    const nlohmann::json record{
        {scene_keys::kPrefab, idToJson(base)},
        {scene_keys::kId, idToJson(newObjectId())},
    };

    return createPrefab(folder, name, record);
}

std::optional<fs::path> ProjectFiles::createFolder(const fs::path& folder, std::string_view name)
{
    const fs::path relative = folder / fromUtf8(std::string(name));
    if (!isValidResourceName(*findNewResourceType(kFolderKind), name) || !canModify(relative)) {
        return std::nullopt;
    }
    std::error_code ec;
    if (fs::exists(m_project.directory() / relative, ec)
        || !fs::create_directory(m_project.directory() / relative, ec)) {
        return std::nullopt;
    }

    return relative;
}

std::optional<fs::path> ProjectFiles::createScript(
    const fs::path& folder,
    std::string_view name,
    const fs::path& templateDirectory
)
{
    if ((!folder.empty() && !canModify(folder)) || !isValidScriptName(name)) {
        return std::nullopt;
    }
    std::error_code ec;
    std::vector<std::pair<fs::path, std::string>> files;
    for (const std::string_view extension : kScriptExtensions) {
        const fs::path target = m_project.directory() / folder / fromUtf8(std::string(name) + std::string(extension));
        if (fs::exists(target, ec)) {
            log::error("Cannot create script '{}': '{}' already exists", name, toUtf8(target.filename()));

            return std::nullopt;
        }
        auto templateText = platform::readFile(
            templateDirectory / (std::string(kTemplateFileName) + std::string(extension))
        );
        if (!templateText) {
            log::error("Script template is missing in '{}'", toUtf8(templateDirectory));

            return std::nullopt;
        }
        std::string text = std::move(*templateText);
        for (std::size_t at = text.find(kNamePlaceholder); at != std::string::npos;
             at = text.find(kNamePlaceholder, at + name.size())) {
            text.replace(at, kNamePlaceholder.size(), name);
        }
        files.emplace_back(target, std::move(text));
    }
    // Оба файла или ни одного: шаблон проверен до записи.
    for (const auto& [target, text] : files) {
        if (!platform::writeFileAtomically(target, text)) {
            log::error("Cannot write '{}'", toUtf8(target));

            return std::nullopt;
        }
    }

    return folder / fromUtf8(std::string(name) + std::string(kScriptExtensions.back()));
}

std::optional<fs::path> ProjectFiles::createShader(
    const fs::path& folder,
    std::string_view name,
    const fs::path& templateFile
)
{
    const NewResourceType& type = *findNewResourceType(ShaderData::kResourceKind);
    const fs::path relative = folder / fromUtf8(occupiedFileName(type, name));
    if (!isValidResourceName(type, name) || !canModify(relative)) {
        return std::nullopt;
    }
    std::error_code ec;
    if (fs::exists(m_project.directory() / relative, ec)) {
        return std::nullopt;
    }
    if (!fs::copy_file(templateFile, m_project.directory() / relative, ec)) {
        log::error("Cannot create shader '{}' from '{}': {}", name, toUtf8(templateFile), ec.message());

        return std::nullopt;
    }
    m_project.resources().add(relative);

    return relative;
}

std::optional<fs::path> ProjectFiles::createFile(
    std::string_view kind,
    const fs::path& folder,
    std::string_view name,
    const std::function<bool(const fs::path&)>& write
)
{
    const NewResourceType& type = *findNewResourceType(kind);
    const fs::path relative = folder / fromUtf8(occupiedFileName(type, name));
    std::error_code ec;
    if (!isValidResourceName(type, name) || !canModify(relative) || fs::exists(m_project.directory() / relative, ec)) {
        return std::nullopt;
    }
    if (!write(m_project.directory() / relative)) {
        log::error("Cannot write '{}'", toUtf8(relative));

        return std::nullopt;
    }
    m_project.resources().add(relative);

    return relative;
}

std::optional<fs::path> ProjectFiles::createMaterial(
    const fs::path& folder,
    std::string_view name,
    const MaterialData& data
)
{
    return createFile(MaterialData::kResourceKind, folder, name, [&](const fs::path& file) {
        return writeMaterialFile(file, data);
    });
}

std::optional<fs::path> ProjectFiles::createPhysicsMaterial(
    const fs::path& folder,
    std::string_view name,
    const PhysicsMaterialData& data
)
{
    return createFile(PhysicsMaterialData::kResourceKind, folder, name, [&](const fs::path& file) {
        return writePhysicsMaterialFile(file, data);
    });
}

std::optional<fs::path> ProjectFiles::createTerrainLayer(
    const fs::path& folder,
    std::string_view name,
    const TerrainLayerData& data
)
{
    return createFile(TerrainLayerData::kResourceKind, folder, name, [&](const fs::path& file) {
        return writeTerrainLayerFile(file, data);
    });
}

std::optional<fs::path> ProjectFiles::createNoise(
    const fs::path& folder,
    std::string_view name,
    const NoiseSettings& settings
)
{
    return createFile(NoiseData::kResourceKind, folder, name, [&](const fs::path& file) {
        return writeNoiseFile(file, settings);
    });
}

std::optional<fs::path> ProjectFiles::createNoiseTexture(
    const fs::path& folder,
    std::string_view name,
    const NoiseTextureSettings& texture
)
{
    return createFile(kNoiseTextureKind, folder, name, [&](const fs::path& file) {
        return writeNoiseTextureFile(file, texture);
    });
}

std::optional<fs::path> ProjectFiles::createTerrain(
    const fs::path& folder,
    std::string_view name,
    const TerrainData& data
)
{
    return createFile(TerrainData::kResourceKind, folder, name, [&](const fs::path& file) {
        return TerrainFileWriter().write(file, data);
    });
}

std::optional<fs::path> ProjectFiles::createFoliage(
    const fs::path& folder,
    std::string_view name,
    const FoliageData& data
)
{
    return createFile(FoliageData::kResourceKind, folder, name, [&](const fs::path& file) {
        return writeFoliageFile(file, data);
    });
}

std::optional<fs::path> ProjectFiles::createTheme(const fs::path& folder, std::string_view name, const ThemeData& data)
{
    return createFile(ThemeData::kResourceKind, folder, name, [&](const fs::path& file) {
        return writeThemeFile(file, data);
    });
}

std::optional<fs::path> ProjectFiles::createTranslation(
    const fs::path& folder,
    std::string_view name,
    const TranslationData& data
)
{
    return createFile(TranslationData::kResourceKind, folder, name, [&](const fs::path& file) {
        return writeTranslationFile(file, data);
    });
}

std::optional<fs::path> ProjectFiles::createParticleEffect(
    const fs::path& folder,
    std::string_view name,
    const ParticleEffectData& data
)
{
    return createFile(ParticleEffectData::kResourceKind, folder, name, [&](const fs::path& file) {
        return writeParticleEffectFile(file, data);
    });
}

std::optional<fs::path> ProjectFiles::createBehaviorTree(
    const fs::path& folder,
    std::string_view name,
    const BehaviorTreeData& data
)
{
    return createFile(BehaviorTreeData::kResourceKind, folder, name, [&](const fs::path& file) {
        return writeBehaviorTreeFile(file, data);
    });
}

std::optional<fs::path> ProjectFiles::createAnimation(
    const fs::path& folder,
    std::string_view name,
    const AnimationData& data
)
{
    return createFile(AnimationData::kResourceKind, folder, name, [&](const fs::path& file) {
        return writeAnimationFile(file, data);
    });
}

std::optional<fs::path> ProjectFiles::rename(const fs::path& path, const std::string& newName)
{
    if (!canModify(path) || !isValidFileName(newName) || newName == Project::fileName()) {
        return std::nullopt;
    }
    const fs::path target = path.parent_path() / fromUtf8(newName);
    if (target.extension() == ResourceDatabase::metaExtension()) {
        return std::nullopt;
    }
    std::error_code ec;
    if (fs::exists(m_project.directory() / target, ec)) {
        return std::nullopt;
    }
    fs::rename(m_project.directory() / path, m_project.directory() / target, ec);
    if (ec) {
        log::error("Cannot rename '{}': {}", toUtf8(path), ec.message());

        return std::nullopt;
    }
    m_project.resources().moved(path, target);
    if (fs::exists(m_project.directory() / companionOf(path), ec)) {
        fs::rename(m_project.directory() / companionOf(path), m_project.directory() / companionOf(target), ec);
        if (!ec) {
            m_project.resources().moved(companionOf(path), companionOf(target));
        }
    }

    return target;
}

bool ProjectFiles::remove(const fs::path& path)
{
    if (!canModify(path)) {
        return false;
    }
    std::error_code ec;
    fs::remove_all(m_project.directory() / path, ec);
    if (ec) {
        log::error("Cannot delete '{}': {}", toUtf8(path), ec.message());

        return false;
    }
    m_project.resources().removed(path);
    if (fs::remove(m_project.directory() / companionOf(path), ec)) {
        m_project.resources().removed(companionOf(path));
    }

    return true;
}

} // namespace yqlora::editor
