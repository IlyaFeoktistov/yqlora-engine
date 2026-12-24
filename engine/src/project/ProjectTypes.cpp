#include "yqlora/project/ProjectTypes.hpp"

#include "yqlora/project/BuildSettings.hpp"
#include "yqlora/project/GeneralSettings.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/scene/SceneSerializer.hpp"

namespace yqlora {

GamePlatform currentGamePlatform()
{
#if defined(_WIN32)
    return GamePlatform::Windows;
#else
    return GamePlatform::Linux;
#endif
}

void registerProjectTypes(TypeRegistry& registry)
{
    registry.registerSettings<SettingsSection>();

    registry.registerSettings<GeneralSettings>("general")
        .property("gameName", &GeneralSettings::gameName)
        .property("gameVersion", &GeneralSettings::gameVersion)
        .property("company", &GeneralSettings::company)
        .property(kStartupSceneProperty, &GeneralSettings::startupScene)
        .resource(SceneSerializer::kResourceKind)
        .property("icon", &GeneralSettings::icon)
        .resource(TextureData::kResourceKind)
        .property("globalNodes", &GeneralSettings::globalNodes)
        .property("engineSplash", &GeneralSettings::engineSplash)
        .property("splashScreens", &GeneralSettings::splashScreens)
        .property("translations", &GeneralSettings::translations)
        .resource(TranslationData::kResourceKind);

    registry.registerSettings<BuildSettings>("build")
        .property("scenes", &BuildSettings::scenes)
        .property("alwaysInclude", &BuildSettings::alwaysInclude, PropertyHint::ProjectFolder)
        .property("targets", &BuildSettings::targets)
        .property("configuration", &BuildSettings::configuration)
        .property("output", &BuildSettings::output);
}

} // namespace yqlora
