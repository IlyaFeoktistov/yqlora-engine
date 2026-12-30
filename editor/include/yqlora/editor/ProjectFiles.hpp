#pragma once

#include "yqlora/ai/BehaviorTree.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

struct AnimationData;
struct ParticleEffectData;
struct ThemeData;
struct TranslationData;

class Project;
class SceneSerializer;
struct MaterialData;
struct PhysicsMaterialData;
struct TerrainData;
struct FoliageData;
struct TerrainLayerData;
struct NoiseSettings;
struct NoiseTextureSettings;
enum class ShaderKind : std::uint8_t;

} // namespace yqlora

namespace yqlora::editor {

// Виды того, что создаётся в Файлах, но не ресурс движка.
inline constexpr std::string_view kFolderKind = "folder";
inline constexpr std::string_view kCppScriptKind = "cppScript";
// Шейдер неба: файл - обычный шейдер, другой только шаблон.
inline constexpr std::string_view kSkyShaderKind = "skyShader";
// Шейдер частиц: тоже обычный шейдер со своим шаблоном.
inline constexpr std::string_view kParticleShaderKind = "particleShader";
inline constexpr std::string_view kPostShaderKind = "postShader";
inline constexpr std::string_view kDecalShaderKind = "decalShader";
// Материал декали: файл - обычный материал, начинается с декали по умолчанию.
inline constexpr std::string_view kDecalMaterialKind = "decalMaterial";
inline constexpr std::string_view kTerrainShaderKind = "terrainShader";
// Материал ландшафта: начинается с материала ландшафта по умолчанию.
inline constexpr std::string_view kTerrainMaterialKind = "terrainMaterial";
// Меню из шаблонов: файл - обычный префаб, другой только шаблон.
inline constexpr std::string_view kMainMenuKind = "mainMenu";
inline constexpr std::string_view kPauseMenuKind = "pauseMenu";
inline constexpr std::string_view kSettingsMenuKind = "settingsMenu";
// Текстура шума: ресурс вида текстуры, но создаётся своим файлом.
inline constexpr std::string_view kNoiseTextureKind = "noiseTexture";

class ProjectFiles;

// Что нужно созданию любого вида: сериализатор сцен и папка ресурсов
// редактора (assets) с шаблонами.
struct NewResourceContext {
    const SceneSerializer& serializer;
    std::filesystem::path assets;
};

// Что можно создать в панели файлов ("Создать ресурс"): строка таблицы
// newResourceTypes(). Новый вид (материал, скрипт Luau) - новая строка, меню
// и окно создания берут всё отсюда, значок - по kind.
struct NewResourceType {
    // Вид результата: T::kResourceKind, kFolderKind, kCppScriptKind или
    // kSkyShaderKind.
    std::string_view kind;
    // Ключ перевода подписи.
    const char* labelKey;
    // Имя, которое предлагается в окне создания (у скрипта оно же имя класса).
    const char* defaultName;
    // Расширение файла, по которому видно, что имя занято; пусто - папка.
    std::string_view extension;
    // Имя - имя класса C++ (isValidScriptName), а не имя файла.
    bool className;
    // Создаёт name в папке folder: путь созданного (у скрипта - .cpp) или
    // nullopt, если имя не годится или занято.
    std::optional<std::filesystem::path> (*create)(
        ProjectFiles& files,
        const std::filesystem::path& folder,
        std::string_view name,
        const NewResourceContext& context
    );
};

std::span<const NewResourceType> newResourceTypes();

// nullptr, если такого вида в таблице нет.
const NewResourceType* findNewResourceType(std::string_view kind);

// Шаблон C++-скрипта среди ресурсов редактора (assets).
std::filesystem::path cppScriptTemplateDirectory(const std::filesystem::path& assets);

// Шаблон нового шейдера вида kind среди ресурсов редактора (assets).
std::filesystem::path shaderTemplateFile(const std::filesystem::path& assets, ShaderKind kind);

// Шаблоны меню игрока (assets/templates/ui): префабы на MenuActions и
// SettingsMenu, которые "Создать" копирует в проект.
enum class UiTemplate : std::uint8_t {
    MainMenu,
    PauseMenu,
    SettingsMenu,
};

std::filesystem::path uiTemplateFile(const std::filesystem::path& assets, UiTemplate kind);

// Годится как имя класса C++-скрипта: латиница, цифры и "_", не с цифры.
bool isValidScriptName(std::string_view name);

// Годится как имя нового ресурса вида type (без расширения).
bool isValidResourceName(const NewResourceType& type, std::string_view name);

// Файлы внутри папки проекта: дерево для панели файлов и операции над ним.
// Все пути - относительно папки проекта, выйти за её пределы нельзя.
// Вместе с файлами обновляются ресурсы проекта, файлы .meta переезжают следом.
class ProjectFiles {
public:
    struct Entry {
        std::string name;
        std::filesystem::path path;
        bool directory = false;
        std::vector<Entry> children;
    };

    explicit ProjectFiles(Project& project);

    static bool isScene(const std::filesystem::path& path);

    // Файл открывается в окне сцены: сцена или префаб.
    static bool opensAsScene(const std::filesystem::path& path);

    // Дерево файлов: папки первыми, внутри по алфавиту. Файл проекта, файлы
    // .meta и скрытые файлы (имя с точки) не показываются.
    Entry scan() const;

    // Свободное имя для нового ресурса вида type в папке folder: имя по
    // умолчанию, при занятом - с номером ("New Scene 2", "NewScript2").
    std::string suggestName(const NewResourceType& type, const std::filesystem::path& folder) const;

    // То же от своего имени base ("Bark", при занятом "Bark 2").
    std::string suggestName(
        const NewResourceType& type,
        const std::filesystem::path& folder,
        std::string_view base
    ) const;

    // Новая пустая сцена name.yscene в папке folder. nullopt, если имя
    // не годится или занято.
    std::optional<std::filesystem::path> createScene(
        const std::filesystem::path& folder,
        std::string_view name,
        const SceneSerializer& serializer
    );

    // Новый префаб name.yprefab в папке folder: тот же формат, что у сцены,
    // корень - пустой Node3D с именем префаба. nullopt, если имя не годится
    // или занято.
    std::optional<std::filesystem::path> createPrefab(
        const std::filesystem::path& folder,
        std::string_view name,
        const SceneSerializer& serializer
    );

    // Новый префаб name.yprefab в папке folder с корнем root - веткой в
    // формате сцены (SceneBranches). nullopt, если имя не годится или занято.
    std::optional<std::filesystem::path> createPrefab(
        const std::filesystem::path& folder,
        std::string_view name,
        const nlohmann::json& root
    );

    // Префаб name.yprefab в папке folder - копия префаба-шаблона templateFile
    // (ID узлов внутри префаба свои у каждого файла, ссылки между ними
    // остаются целы; ID ресурса копия получает свой). nullopt, если имя не
    // годится, занято или шаблон не читается.
    std::optional<std::filesystem::path> createPrefabFromTemplate(
        const std::filesystem::path& folder,
        std::string_view name,
        const std::filesystem::path& templateFile
    );

    // Вариант префаба или модели base: новый префаб name.yprefab в папке
    // folder, корень которого - экземпляр base без переопределений.
    std::optional<std::filesystem::path> createVariant(
        const std::filesystem::path& folder,
        std::string_view name,
        ResourceId base
    );

    // Новая папка name в папке folder. nullopt, если имя не годится или занято.
    std::optional<std::filesystem::path> createFolder(const std::filesystem::path& folder, std::string_view name);

    // C++-скрипт name в папке folder: name.hpp и name.cpp из шаблона
    // templateDirectory с подставленным именем класса. Скрипт сам
    // регистрируется в модуле игры (YQLORA_REGISTER_SCRIPT), список файлов
    // сборки находит его сам. Возвращает путь к .cpp; nullopt, если имя
    // не годится или файлы с ним уже есть (причина в логе).
    std::optional<std::filesystem::path> createScript(
        const std::filesystem::path& folder,
        std::string_view name,
        const std::filesystem::path& templateDirectory
    );

    // Шейдер name.yshader в папке folder, копия шаблона templateFile.
    // nullopt, если имя не годится, занято или шаблона нет (причина в логе).
    std::optional<std::filesystem::path> createShader(
        const std::filesystem::path& folder,
        std::string_view name,
        const std::filesystem::path& templateFile
    );

    // Материал name.ymat в папке folder со значениями data (новый -
    // MaterialData{}: шейдер Standard, белый). nullopt, если имя не годится,
    // занято или файл не записался.
    std::optional<std::filesystem::path> createMaterial(
        const std::filesystem::path& folder,
        std::string_view name,
        const MaterialData& data
    );

    // Физический материал name.yphysmat в папке folder со значениями data.
    // nullopt, если имя не годится, занято или файл не записался.
    std::optional<std::filesystem::path> createPhysicsMaterial(
        const std::filesystem::path& folder,
        std::string_view name,
        const PhysicsMaterialData& data
    );
    std::optional<std::filesystem::path> createTerrain(
        const std::filesystem::path& folder,
        std::string_view name,
        const TerrainData& data
    );

    // Растительность name.yfoliage в папке folder со значениями data.
    // nullopt, если имя не годится, занято или файл не записался.
    std::optional<std::filesystem::path> createFoliage(
        const std::filesystem::path& folder,
        std::string_view name,
        const FoliageData& data
    );

    // Слой ландшафта name.yterrainlayer в папке folder со значениями data.
    // nullopt, если имя не годится, занято или файл не записался.
    std::optional<std::filesystem::path> createTerrainLayer(
        const std::filesystem::path& folder,
        std::string_view name,
        const TerrainLayerData& data
    );

    // Шум name.ynoise в папке folder с настройками settings. nullopt, если
    // имя не годится, занято или файл не записался.
    std::optional<std::filesystem::path> createNoise(
        const std::filesystem::path& folder,
        std::string_view name,
        const NoiseSettings& settings
    );

    // Текстура шума name.ynoisetex в папке folder с настройками texture.
    // nullopt, если имя не годится, занято или файл не записался.
    std::optional<std::filesystem::path> createNoiseTexture(
        const std::filesystem::path& folder,
        std::string_view name,
        const NoiseTextureSettings& texture
    );

    // Тема интерфейса игрока name.ytheme в папке folder со значениями data
    // (новая - пустая: всё как у темы по умолчанию). nullopt, если имя не
    // годится, занято или файл не записался.
    std::optional<std::filesystem::path> createTheme(
        const std::filesystem::path& folder,
        std::string_view name,
        const ThemeData& data
    );

    // Перевод текстов игры name.ytr в папке folder (новый - английский и
    // без текстов). nullopt, если имя не годится, занято или файл не записался.
    std::optional<std::filesystem::path> createTranslation(
        const std::filesystem::path& folder,
        std::string_view name,
        const TranslationData& data
    );

    // Эффект частиц name.yparticles в папке folder. nullopt, если имя не
    // годится, занято или файл не записался.
    std::optional<std::filesystem::path> createParticleEffect(
        const std::filesystem::path& folder,
        std::string_view name,
        const ParticleEffectData& data
    );

    // Дерево поведения name.ybehavior в папке folder. nullopt, если имя не
    // годится, занято или файл не записался.
    std::optional<std::filesystem::path> createBehaviorTree(
        const std::filesystem::path& folder,
        std::string_view name,
        const BehaviorTreeData& data
    );

    // Анимация name.yanim в папке folder. nullopt, если имя не годится,
    // занято или файл не записался.
    std::optional<std::filesystem::path> createAnimation(
        const std::filesystem::path& folder,
        std::string_view name,
        const AnimationData& data
    );

    // Переименовывает файл или папку в той же папке. Возвращает новый путь;
    // nullopt, если имя недопустимо, занято или путь трогать нельзя.
    std::optional<std::filesystem::path> rename(const std::filesystem::path& path, const std::string& newName);

    // Удаляет файл или папку со всем содержимым.
    bool remove(const std::filesystem::path& path);

    // Путь указывает внутрь проекта и это не сам файл проекта и не корень папки.
    bool canModify(const std::filesystem::path& path) const;

private:
    // Новый файл name вида kind в папке folder, который пишет write (полный
    // путь); nullopt, если имя не годится, занято или файл не записался.
    std::optional<std::filesystem::path> createFile(
        std::string_view kind,
        const std::filesystem::path& folder,
        std::string_view name,
        const std::function<bool(const std::filesystem::path&)>& write
    );

    Project& m_project;
};

} // namespace yqlora::editor
