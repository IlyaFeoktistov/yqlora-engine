#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/JsonFile.hpp>
#include <yqlora/core/PlayerChoices.hpp>
#include <yqlora/i18n/GameLanguage.hpp>
#include <yqlora/i18n/Localization.hpp>
#include <yqlora/i18n/TranslationFile.hpp>
#include <yqlora/import/ImportLoaders.hpp>
#include <yqlora/import/PackageBuild.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/project/GeneralSettings.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/ui/Label.hpp>
#include <yqlora/ui/UiCanvas.hpp>

#include <algorithm>
#include <filesystem>
#include <optional>
#include <string>

using namespace yqlora;
namespace fs = std::filesystem;

namespace {

// Проект с переводами игры на английский и русский в General.
struct Fixture {
    Fixture()
    {
        REQUIRE(Project::create(directory, "Game", registry));
        project = Project::open(directory, registry);
        REQUIRE(project);
        services.setProject(&*project);
        english = translation("texts/en.ytr", {"en", {{"menu.play", "Play"}, {"menu.quit", "Quit"}}});
        russian = translation("texts/ru.ytr", {"ru", {{"menu.play", "Играть"}}});
        project->settings().get<GeneralSettings>().translations = {{english}, {russian}};
    }

    ~Fixture()
    {
        services.setProject(nullptr);
    }

    ResourceId translation(const std::string& path, const TranslationData& data)
    {
        fs::create_directories((directory / path).parent_path());
        REQUIRE(writeTranslationFile(directory / path, data));

        return project->resources().add(path);
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    fs::path directory = test::freshDirectory("game_language");
    std::optional<Project> project;
    ResourceId english = 0;
    ResourceId russian = 0;
};

} // namespace

TEST_CASE("Translation file: texts by key go to the file and back, a wrong document is refused")
{
    const TranslationData data{.language = "ru", .texts = {{"b", "Б"}, {"a", "А"}}};
    std::string error;
    const auto back = translationFromJson(translationToJson(data), error);
    REQUIRE(back);
    CHECK(back->language == "ru");
    // В файле ключи по алфавиту.
    CHECK(back->texts == std::vector<TranslationEntry>{{"a", "А"}, {"b", "Б"}});
    CHECK(translationToJson(data)["texts"]["a"] == "А");

    CHECK_FALSE(translationFromJson(nlohmann::json{{"version", 1}, {"texts", nlohmann::json::object()}}, error));
    CHECK_FALSE(translationFromJson(nlohmann::json{{"version", 1}, {"language", "ru"}, {"texts", {{"a", 5}}}}, error));
    CHECK(error.find("'a'") != std::string::npos);
    CHECK_FALSE(translationFromJson(nlohmann::json{{"version", 99}, {"language", "ru"}}, error));
}

TEST_CASE_FIXTURE(Fixture, "Game language: a label with a key shows the text of the language and changes with it")
{
    GameLanguage& language = services.language();
    CHECK(language.languages() == std::vector<std::string>{"en", "ru"});
    // Без выбора и без локализации движка - английский.
    CHECK(language.current() == "en");

    Scene scene(services);
    auto& canvas = scene.createRoot<UiCanvas>("Canvas");
    auto& label = canvas.addChild<Label>("Title");
    label.setText("menu.play");
    label.setTranslate(true);
    CHECK(label.shownText() == "Play");

    const std::uint64_t texts = language.textsRevision();
    REQUIRE(language.set("ru"));
    CHECK(language.textsRevision() != texts);
    CHECK(label.shownText() == "Играть");
    // Нет в русском - английский текст игры; нет нигде - сам ключ.
    CHECK(language.translate("menu.quit") == "Quit");
    CHECK(language.translate("menu.missing") == "menu.missing");

    CHECK_FALSE(language.set("de"));
    CHECK(language.current() == "ru");
    language.reset();
    CHECK(language.current() == "en");
}

TEST_CASE_FIXTURE(Fixture, "Game language: the game wins over the engine, the engine language is the default")
{
    Localization engine(YQLORA_LOCALES_DIR);
    REQUIRE(engine.load("ru"));
    Localization::setActive(&engine);
    // Язык движка (язык системы у игры, редактора в Play) есть у игры.
    CHECK(services.language().current() == "ru");
    // Ключа игры нет - текст движка.
    CHECK(services.language().translate("property.name") == "Имя");
    TranslationData russianTexts = *services.resources().find<TranslationData>(russian);
    russianTexts.texts.push_back({"property.name", "Имя героя"});
    REQUIRE(writeTranslationFile(directory / "texts/ru.ytr", russianTexts));
    services.resources().reload(russian);
    CHECK(services.language().translate("property.name") == "Имя героя");
    Localization::setActive(nullptr);
}

TEST_CASE_FIXTURE(Fixture, "Game language: the choice survives a restart, a translation is packed by its reference")
{
    REQUIRE(services.language().set("ru"));
    const auto file = test::freshDirectory("language_choice") / std::string(kUserSettingsFile);
    REQUIRE(writePlayerChoices(services, file));
    CHECK(readJsonFile(file)->at("language") == "ru");

    EngineServices again(input, registry);
    readPlayerChoices(again, file);
    CHECK(again.language().chosen() == "ru");
    again.setProject(&*project);
    CHECK(again.language().current() == "ru");
    again.setProject(nullptr);

    addImportLoaders(services.resources());
    const PackageContents contents = collectPackageFiles(services.resources(), *project, registry);
    CHECK(std::ranges::find(contents.files, english) != contents.files.end());
    CHECK(std::ranges::find(contents.files, russian) != contents.files.end());
}
