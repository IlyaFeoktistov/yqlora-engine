#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/i18n/Translation.hpp"
#include "yqlora/project/SettingsSection.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/Prefab.hpp"

#include <string>
#include <vector>

namespace yqlora {

class EngineServices;

// Своя заставка игры: картинка на seconds секунд вместе с появлением и
// исчезновением.
struct SplashPicture {
    // Сколько длится заставка, если её не задали.
    static constexpr float kDefaultSeconds = 2.0f;

    Ref<TextureAsset> picture;
    float seconds = kDefaultSeconds;
};

// Общие сведения об игре.
class YQLORA_API GeneralSettings final : public SettingsSection {
public:
    YQLORA_TYPE(GeneralSettings, SettingsSection)

    // Версия новой игры. Это версия для игроков, её задаёт разработчик игры;
    // версия формата проекта - другое (Project::formatVersion).
    static constexpr std::string_view defaultGameVersion()
    {
        return "0.0.1";
    }

    std::string gameName;
    std::string gameVersion{defaultGameVersion()};
    std::string company;
    // Сцена, которая открывается вместе с проектом и запускается в игре.
    ResourceRef startupScene;
    // Иконка окна игры (и позже исполняемого файла): текстура проекта.
    ResourceRef icon;
    // Префабы, которые ставятся под корень дерева игры при её начале и живут
    // всю игру, через смены сцен (SceneRequests): менеджер игры, музыка, меню паузы.
    std::vector<Ref<Prefab>> globalNodes;
    // Анимированная заставка движка в начале собранной игры.
    bool engineSplash = true;
    // Заставки игры после заставки движка, по порядку.
    std::vector<SplashPicture> splashScreens;
    // Переводы текстов игры, по одному на язык (GameLanguage).
    std::vector<Ref<TranslationData>> translations;
};

// Раздел General открытого проекта; без проекта - значения по умолчанию.
YQLORA_API const GeneralSettings& generalSettingsOf(const EngineServices& services);

// Пределы длительности своей заставки: короче мелькнёт, длиннее - уже не заставка.
inline constexpr float kMinSplashSeconds = 0.5f;
inline constexpr float kMaxSplashSeconds = 10.0f;

// Имя свойства startupScene в реестре: по нему редактор ставит стартовую сцену командой с отменой.
inline constexpr char kStartupSceneProperty[] = "startupScene";

} // namespace yqlora

YQLORA_RECORD(
    yqlora::SplashPicture,
    field("picture", &yqlora::SplashPicture::picture),
    field("seconds", &yqlora::SplashPicture::seconds).range(yqlora::kMinSplashSeconds, yqlora::kMaxSplashSeconds)
)
