#include "EngineRegistry.hpp"
#include "LoadFile.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/FontInspection.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/i18n/Localization.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/platform/Files.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scripting/GameModule.hpp>
#include <yqlora/text/FontCache.hpp>
#include <yqlora/text/FontData.hpp>
#include <yqlora/text/FontFace.hpp>
#include <yqlora/text/FontLoader.hpp>
#include <yqlora/text/TextLayout.hpp>
#include <yqlora/text/TextMarkup.hpp>
#include <yqlora/text/Utf8.hpp>
#include <yqlora/ui/BoxContainer.hpp>
#include <yqlora/ui/Label.hpp>
#include <yqlora/ui/UiCanvas.hpp>
#include <yqlora/ui/UiDrawList.hpp>
#include <yqlora/ui/UiDrawing.hpp>
#include <yqlora/ui/UiSystem.hpp>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kSize = 32.0f;
// Знак "circle-dot" из шрифта значков: его нет в шрифте по умолчанию.
constexpr std::string_view kIcon = "\xEE\x8D\x85";

struct Fixture {
    Fixture()
    {
        canvas = &scene.createRoot<UiCanvas>();
        canvas->setScaleMode(CanvasScale::ConstantPixelSize);
        scene.system<UiSystem>()->setScreenSize(Vec2(800.0f, 600.0f));
    }

    FontCache& fonts()
    {
        return services.fonts();
    }

    TextLayout layout(std::string_view text, float wrap = 0.0f, ResourceId font = builtin::kDefaultFont)
    {
        return layoutText(fonts(), {.font = font, .size = kSize, .color = Vec4(1.0f)}, plainText(text), wrap);
    }

    // Шрифт значков движка ресурсом времени работы: в нём нет латиницы.
    ResourceId iconFont()
    {
        const auto bytes = platform::readFile(std::filesystem::path(YQLORA_ASSETS_DIR) / "fonts" / "lucide.ttf");
        REQUIRE(bytes);

        return services.resources().addRuntime(FontData{.bytes = *bytes, .fallbacks = {}});
    }

    UiSystem& ui()
    {
        return *scene.system<UiSystem>();
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    UiCanvas* canvas = nullptr;
};

float widthOf(const TextLayout& layout)
{
    return layout.lines.empty() ? 0.0f : layout.lines.front().width;
}

} // namespace

TEST_CASE("decodeUtf8: Latin, Cyrillic, symbols outside the basic plane and broken bytes")
{
    CHECK(decodeUtf8("A").code == U'A');
    CHECK(decodeUtf8("Ж").code == U'Ж');
    CHECK(decodeUtf8("Ж").length == 2);
    CHECK(decodeUtf8("\xF0\x9F\x98\x80").code == U'\U0001F600');
    CHECK(decodeUtf8("\xF0\x9F\x98\x80").length == 4);
    CHECK(decodeUtf8("\xC3").code == kReplacementChar);
    CHECK(decodeUtf8("\xFF!").length == 1);
}

TEST_CASE("parseMarkup: colour and size tags make spans, wrong tags stay text")
{
    const MarkedText marked = parseMarkup("a[color=#ff0000]b[size=48]c[/size][/color]d [[x] [bold]e");

    CHECK(marked.text == "abcd [x] [bold]e");
    REQUIRE(marked.spans.size() == 4);
    CHECK_FALSE(marked.spans[0].color);
    CHECK(marked.spans[1].begin == 1);
    CHECK(marked.spans[1].color == Vec4(1.0f, 0.0f, 0.0f, 1.0f));
    CHECK_FALSE(marked.spans[1].size);
    CHECK(marked.spans[2].size == 48.0f);
    CHECK(marked.spans[2].color == Vec4(1.0f, 0.0f, 0.0f, 1.0f));
    CHECK_FALSE(marked.spans[3].color);
    CHECK(marked.spans[3].end == marked.text.size());

    // Цвет с прозрачностью; закрывающий тег без открытого - текст.
    CHECK(parseMarkup("[color=#00000080]a").spans.back().color->a == doctest::Approx(128.0f / 255.0f));
    CHECK(parseMarkup("[/size]").text == "[/size]");
    CHECK(parseMarkup("[color=red]").text == "[color=red]");
}

TEST_CASE_FIXTURE(Fixture, "Text: Russian and Latin are shaped with kerning")
{
    // В Noto Sans пара AV ближе друг к другу, чем буквы порознь.
    CHECK(widthOf(layout("AV")) < widthOf(layout("A")) + widthOf(layout("V")) - 1.0f);

    const TextLayout russian = layout("Привет, мир");
    REQUIRE(russian.glyphs.size() == 11);
    for (const PlacedGlyph& glyph : russian.glyphs) {
        CHECK(glyph.glyph != 0);
        CHECK(glyph.face == fonts().face(builtin::kDefaultFont));
    }
    // Перо идёт слева направо.
    CHECK(russian.glyphs[1].pen.x > russian.glyphs[0].pen.x);
    CHECK(russian.lines.size() == 1);
    CHECK(russian.size.y == doctest::Approx(fonts().face(builtin::kDefaultFont)->metrics().lineHeight() * kSize));
}

TEST_CASE_FIXTURE(Fixture, "Text: a glyph missing in the font is taken from a fallback font")
{
    const ResourceId icons = iconFont();
    const FontFace* iconFace = fonts().face(icons);
    REQUIRE(iconFace);
    REQUIRE_FALSE(iconFace->hasGlyph(U'A'));

    const TextLayout mixed = layout(std::string("A") + std::string(kIcon), 0.0f, icons);

    REQUIRE(mixed.glyphs.size() == 2);
    // Буквы в шрифте значков нет: она из шрифта по умолчанию, последнего запасного.
    CHECK(mixed.glyphs[0].face == fonts().face(builtin::kDefaultFont));
    CHECK(mixed.glyphs[1].face == iconFace);
    CHECK(mixed.glyphs[1].glyph != 0);

    // Запасные из настроек импорта идут раньше шрифта по умолчанию.
    const auto bytes = platform::readFile(std::filesystem::path(YQLORA_ASSETS_DIR) / "fonts" / "NotoSans-Regular.ttf");
    const ResourceId withFallback = services.resources().addRuntime(FontData{.bytes = *bytes, .fallbacks = {icons}});
    const std::vector<const FontFace*> chain = fonts().chain(withFallback);
    REQUIRE(chain.size() == 3);
    CHECK(chain[1] == iconFace);
    CHECK(chain[2] == fonts().face(builtin::kDefaultFont));
}

TEST_CASE_FIXTURE(Fixture, "Text: lines wrap at spaces by width, a word longer than the line breaks inside")
{
    const float full = widthOf(layout("one two three"));
    const float twoWords = widthOf(layout("one two"));

    const TextLayout wrapped = layout("one two three", twoWords + 1.0f);
    REQUIRE(wrapped.lines.size() == 2);
    CHECK(wrapped.lines[0].width == doctest::Approx(twoWords));
    CHECK(wrapped.lines[1].width == doctest::Approx(widthOf(layout("three"))));
    CHECK(wrapped.lines[1].top == doctest::Approx(wrapped.lines[0].height));
    CHECK(wrapped.size.x < full);

    // "\n" рвёт строку всегда, пустая строка тоже занимает высоту.
    CHECK(layout("a\n\nb").lines.size() == 3);

    const TextLayout word = layout("abcdefghij", widthOf(layout("abcd")) + 1.0f);
    CHECK(word.lines.size() >= 3);
    for (const TextLine& line : word.lines) {
        CHECK(line.width <= widthOf(layout("abcd")) + 1.0f);
    }
}

TEST_CASE_FIXTURE(Fixture, "Text: the atlas grows without moving the glyphs already in it")
{
    const FontFace& face = *fonts().face(builtin::kDefaultFont);
    const AtlasGlyph first = fonts().glyph(face, 36);
    REQUIRE_FALSE(first.empty());
    const auto pixelsOf = [&](const AtlasGlyph& glyph) {
        const TextureData& texture = fonts().atlas().texture();
        std::vector<std::uint8_t> pixels;
        for (int row = glyph.y; row < glyph.y + glyph.height; ++row) {
            const auto begin = texture.pixels.begin() + (row * texture.width + glyph.x) * 4;
            pixels.insert(pixels.end(), begin, begin + glyph.width * 4);
        }

        return pixels;
    };
    const std::vector<std::uint8_t> before = pixelsOf(first);
    const int height = fonts().atlas().texture().height;

    // Глифов, пока атлас не вырастет.
    for (unsigned glyph = 37; fonts().atlas().texture().height == height && glyph < 2000; ++glyph) {
        fonts().glyph(face, glyph);
    }

    REQUIRE(fonts().atlas().texture().height > height);
    const AtlasGlyph& after = fonts().glyph(face, 36);
    CHECK(after.x == first.x);
    CHECK(after.y == first.y);
    CHECK(pixelsOf(after) == before);
}

TEST_CASE_FIXTURE(Fixture, "Label: its minimum size is its text, a wrapped label grows down in a box")
{
    auto& label = canvas->addChild<Label>();
    label.setText("one two three");
    label.setFontSize(kSize);
    ui().layout();
    CHECK(math::nearlyEqual(label.minimumSize(), layout("one two three").size, math::kEpsilon));

    auto& box = canvas->addChild<VBox>();
    box.rectTransform().setOffsetMax({widthOf(layout("one two")) + 1.0f, 10.0f});
    auto& wrapped = box.addChild<Label>();
    wrapped.setText("one two three");
    wrapped.setFontSize(kSize);
    wrapped.setWrap(true);
    ui().layout();

    // Ширину даёт коробка, высота - две строки при ней.
    CHECK(wrapped.size().x == doctest::Approx(widthOf(layout("one two")) + 1.0f));
    CHECK(wrapped.size().y == doctest::Approx(layout("one two three", wrapped.size().x).size.y));
    CHECK(wrapped.textSize().y > label.textSize().y * 1.5f);
}

TEST_CASE_FIXTURE(Fixture, "Label: glyphs are drawn from the atlas with the distance field, aligned in the rectangle")
{
    auto& label = canvas->addChild<Label>();
    label.setText("Hi");
    label.setFontSize(kSize);
    label.setAlign(TextAlign::Right);
    label.rectTransform().setOffsetMax({400.0f, 100.0f});
    ui().layout();

    UiDrawList list;
    drawUi(ui(), list);

    REQUIRE(list.batches().size() == 1);
    CHECK(list.batches()[0].distanceField);
    CHECK(list.batches()[0].texture == fonts().atlasTexture());
    CHECK(list.vertices().size() == 2 * 6);
    // Справа: последний глиф кончается у правого края, с точностью до поля вокруг него.
    float right = 0.0f;
    for (const UiVertex& vertex : list.vertices()) {
        right = std::max(right, vertex.position.x);
    }
    CHECK(right == doctest::Approx(400.0f).epsilon(0.02));
}

TEST_CASE_FIXTURE(Fixture, "Label: a key of the translation changes with the language")
{
    const std::filesystem::path locales = test::freshDirectory("ui_text_locales");
    test::writeFile(locales / "en.json", R"({"menu": {"start": "Start"}})");
    test::writeFile(locales / "ru.json", R"({"menu": {"start": "Начать игру"}})");
    Localization localization(locales);
    REQUIRE(localization.load("en"));
    Localization::setActive(&localization);

    auto& label = canvas->addChild<Label>();
    label.setText("menu.start");
    label.setTranslate(true);
    scene.updateTransforms();
    CHECK(label.shownText() == "Start");
    const float english = label.textSize().x;

    REQUIRE(localization.load("ru"));
    scene.updateTransforms();

    CHECK(label.shownText() == "Начать игру");
    CHECK(label.textSize().x > english);
    Localization::setActive(nullptr);
}

TEST_CASE("FontLoader: a font file is a font with its fallbacks, a broken file is an error")
{
    const std::filesystem::path directory = test::freshDirectory("font_loader");
    std::filesystem::copy_file(
        std::filesystem::path(YQLORA_ASSETS_DIR) / "fonts" / "NotoSans-Regular.ttf",
        directory / "text.ttf"
    );
    const nlohmann::json import = fontImportToJson(std::vector<ResourceId>{0x1234});
    const LoadResult loaded = test::loadFile(FontLoader{}, directory / "text.ttf", import);
    REQUIRE(loaded.error.empty());
    REQUIRE(loaded.resources.size() == 1);
    const auto* font = static_cast<const FontData*>(loaded.resources[0].data.get());
    CHECK_FALSE(font->bytes.empty());
    CHECK(font->fallbacks == std::vector<ResourceId>{0x1234});
    CHECK(fontFallbacksFromJson(import) == std::vector<ResourceId>{0x1234});
    CHECK(fontImportToJson({}) == nlohmann::json::object());

    test::writeFile(directory / "broken.ttf", "not a font");
    CHECK_FALSE(test::loadFile(FontLoader{}, directory / "broken.ttf").error.empty());
}

TEST_CASE("Font inspection: fallbacks from the import settings, applied with a new revision")
{
    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    std::string error;
    const auto created = editor::createProject(test::freshDirectory("font_inspection"), "Game", serializer, error);
    REQUIRE(created);
    const std::filesystem::path directory = created->directory();
    std::filesystem::copy_file(
        std::filesystem::path(YQLORA_ASSETS_DIR) / "fonts" / "NotoSans-Regular.ttf",
        directory / "text.ttf"
    );
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    editor::EditorSession session{services, serializer, gameModule};
    REQUIRE(session.open(*Project::open(directory, registry)));
    const ResourceId font = session.project()->resources().id("text.ttf");

    const auto inspected = editor::inspectFont(session, font);
    REQUIRE(inspected);
    CHECK(inspected->editable);
    CHECK(inspected->fallbacks.empty());
    const std::uint64_t before = session.resources().get<FontData>(font).revision;

    REQUIRE(editor::applyFontImport(session, font, {builtin::kDefaultFont}));
    const auto after = editor::inspectFont(session, font);
    CHECK(after->fallbacks == std::vector<ResourceId>{builtin::kDefaultFont});
    const LoadedData<FontData> reloaded = session.resources().get<FontData>(font);
    CHECK(reloaded.revision > before);
    CHECK(reloaded.data->fallbacks == std::vector<ResourceId>{builtin::kDefaultFont});

    // Встроенный шрифт только читается.
    CHECK_FALSE(editor::inspectFont(session, builtin::kDefaultFont)->editable);
}
