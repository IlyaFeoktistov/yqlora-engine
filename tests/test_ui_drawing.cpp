#include "EngineRegistry.hpp"
#include "RecordingDevice.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/render/FrameData.hpp>
#include <yqlora/render/FrameExtract.hpp>
#include <yqlora/render/Renderer.hpp>
#include <yqlora/render/TextureData.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/ui/BuiltinSprites.hpp>
#include <yqlora/ui/Image.hpp>
#include <yqlora/ui/Panel.hpp>
#include <yqlora/ui/UiCanvas.hpp>
#include <yqlora/ui/UiDrawList.hpp>
#include <yqlora/ui/UiDrawing.hpp>
#include <yqlora/ui/UiSystem.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

using namespace yqlora;
using yqlora::test::CommandKind;
using yqlora::test::RecordingDevice;

namespace {

// Экран интерфейса - размер окна тестового устройства, пиксель в пиксель.
constexpr float kScreen = static_cast<float>(RecordingDevice::kBackBufferSize);

bool near(const Vec2& a, const Vec2& b)
{
    return math::nearlyEqual(a, b, math::kEpsilon);
}

// Альфа пикселя (x, y) картинки.
int alphaAt(const TextureData& texture, int x, int y)
{
    return texture.pixels[static_cast<std::size_t>((y * texture.width + x) * 4 + 3)];
}

struct Fixture {
    Fixture()
    {
        canvas = &scene.createRoot<UiCanvas>();
        canvas->setScaleMode(CanvasScale::ConstantPixelSize);
        scene.system<UiSystem>()->setScreenSize(Vec2(kScreen));
    }

    template <typename T = Control>
    T& add(Node& parent, const Rect& rect)
    {
        auto& control = parent.addChild<T>();
        control.rectTransform().setOffsetMin(rect.position);
        control.rectTransform().setOffsetMax(rect.max());

        return control;
    }

    FrameData extract()
    {
        FrameData frame;
        extractUi(scene, frame);

        return frame;
    }

    // Команды кадра frame на тестовом устройстве, начиная с привязки
    // конвейера интерфейса.
    std::vector<test::Command> renderUi(const FrameData& frame)
    {
        auto owned = std::make_unique<RecordingDevice>();
        RecordingDevice& device = *owned;
        Renderer renderer(GraphicsApi::OpenGL, std::move(owned), nullptr);
        renderer.render(frame);
        const auto ui = std::ranges::find_if(device.recorded, [](const test::Command& command) {
            return command.kind == CommandKind::BindPipeline && command.shader == "ui";
        });

        return {ui, device.recorded.end()};
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    UiCanvas* canvas = nullptr;
};

std::size_t countOf(const std::vector<test::Command>& commands, CommandKind kind)
{
    return static_cast<std::size_t>(std::ranges::count(commands, kind, &test::Command::kind));
}

} // namespace

TEST_CASE_FIXTURE(Fixture, "UI drawing: a canvas of 100 panels with one texture is one draw")
{
    for (int i = 0; i < 100; ++i) {
        add<Panel>(*canvas, {Vec2(static_cast<float>(i % 10) * 6.0f), Vec2(5.0f)});
    }

    const FrameData frame = extract();
    REQUIRE(frame.ui.batches.size() == 1);
    CHECK(frame.ui.batches[0].texture.id == builtin::kUiRoundedTexture);
    CHECK(frame.ui.batches[0].texture.data != nullptr);

    const std::vector<test::Command> ui = renderUi(frame);
    REQUIRE_FALSE(ui.empty());
    CHECK(countOf(ui, CommandKind::Draw) == 1);
}

TEST_CASE_FIXTURE(Fixture, "UI drawing: a clipped child is cut by the scissor of its parent")
{
    Control& list = add(*canvas, {Vec2(10.0f), Vec2(30.0f)});
    list.setClipChildren(true);
    add<Panel>(list, {Vec2(0.0f), Vec2(60.0f)});
    // После обрезанной ветки - снова без обрезки: второй пакет.
    add<Panel>(*canvas, {Vec2(0.0f), Vec2(8.0f)});

    const FrameData frame = extract();
    REQUIRE(frame.ui.batches.size() == 2);
    CHECK(frame.ui.batches[0].clip == Rect{Vec2(10.0f), Vec2(30.0f)});
    CHECK_FALSE(frame.ui.batches[1].clip);

    const std::vector<test::Command> ui = renderUi(frame);
    std::vector<rhi::ScissorRect> scissors;
    for (const test::Command& command : ui) {
        if (command.kind == CommandKind::SetScissor) {
            scissors.push_back(command.scissor);
        }
    }
    REQUIRE(scissors.size() == 2);
    CHECK(scissors[0].x == 10);
    CHECK(scissors[0].y == 10);
    CHECK(scissors[0].width == 30);
    CHECK(scissors[0].height == 30);
    CHECK(scissors[1].width == RecordingDevice::kBackBufferSize);
}

TEST_CASE_FIXTURE(Fixture, "UI drawing: the interface goes over the final picture, after exposure and tone mapping")
{
    add<Panel>(*canvas, {Vec2(0.0f), Vec2(8.0f)});
    FrameData frame = extract();
    ViewData view;
    view.exposure = {.factor = 1000.0f, .toneMapping = ToneMapping::AgX};
    frame.views.push_back(view);

    auto owned = std::make_unique<RecordingDevice>();
    RecordingDevice& device = *owned;
    Renderer renderer(GraphicsApi::OpenGL, std::move(owned), nullptr);
    renderer.render(frame);

    std::vector<std::string> shaders;
    for (const test::Command& command : device.recorded) {
        if (command.kind == CommandKind::BindPipeline) {
            shaders.push_back(command.shader);
        }
    }
    // Проход вывода (экспозиция уже в HDR-цели, компрессия - в нём) рисует
    // раньше интерфейса, и интерфейс - последнее, что рисуется в кадре.
    const auto output = std::ranges::find_if(shaders, [](const std::string& name) {
        return name.starts_with("output");
    });
    REQUIRE(output != shaders.end());
    CHECK(shaders.back() == "ui");
    CHECK(std::ranges::find(output, shaders.end(), "ui") != shaders.end());
}

TEST_CASE_FIXTURE(Fixture, "UI drawing: the interface is drawn without a camera too")
{
    add<Panel>(*canvas, {Vec2(0.0f), Vec2(8.0f)});

    const std::vector<test::Command> ui = renderUi(extract());

    CHECK(countOf(ui, CommandKind::Draw) == 1);
}

TEST_CASE("UiDrawList: a nine-slice panel twice the size of its texture keeps the corners at the size of the texture")
{
    UiDrawList list;
    const Vec2 texture(32.0f);
    const Vec4 borders(12.0f);
    list.addNineSlice({Vec2(0.0f), Vec2(64.0f)}, Vec4(1.0f), builtin::kUiRoundedTexture, texture, borders);

    // Девять кусков по два треугольника, один пакет.
    REQUIRE(list.vertices().size() == 9 * 6);
    REQUIRE(list.batches().size() == 1);
    // Вершины куска: левый верхний, левый нижний, правый нижний, ...
    const auto piece = [&](std::size_t index) {
        return std::pair{list.vertices()[index * 6].position, list.vertices()[index * 6 + 2].position};
    };
    CHECK(near(piece(0).first, Vec2(0.0f)));
    CHECK(near(piece(0).second, Vec2(12.0f)));
    // Середина тянется: 64 - 2 * 12.
    CHECK(near(piece(4).first, Vec2(12.0f)));
    CHECK(near(piece(4).second, Vec2(52.0f)));
    CHECK(near(piece(8).second, Vec2(64.0f)));
    // Угол берёт из картинки ровно свои 12 пикселей.
    CHECK(near(list.vertices()[2].uv, Vec2(12.0f / 32.0f)));

    // Прямоугольник меньше двух углов: углы сжимаются, середины нет.
    UiDrawList small;
    small.addNineSlice({Vec2(0.0f), Vec2(12.0f)}, Vec4(1.0f), builtin::kUiRoundedTexture, texture, borders);
    CHECK(small.vertices().size() == 4 * 6);
    CHECK(near(small.vertices()[2].position, Vec2(6.0f)));
}

TEST_CASE_FIXTURE(Fixture, "UI drawing: rotation and scale turn a control and its children around the pivot")
{
    Control& parent = add(*canvas, {Vec2(0.0f), Vec2(20.0f)});
    parent.rectTransform().setRotationDegrees(90.0f);
    Panel& child = add<Panel>(parent, {Vec2(0.0f), Vec2(10.0f)});
    child.setTexture({});
    canvas->setPixelScale(2.0f);
    scene.system<UiSystem>()->layout();

    UiDrawList list;
    drawUi(*scene.system<UiSystem>(), list);

    // Левый верхний угол ребёнка (0, 0) поворачивается вокруг середины
    // родителя (10, 10) по часовой стрелке в (20, 0), затем масштаб холста 2.
    REQUIRE_FALSE(list.vertices().empty());
    CHECK(near(list.vertices()[0].position, Vec2(40.0f, 0.0f)));
}

TEST_CASE_FIXTURE(Fixture, "UI drawing: an image keeping its aspect fits whole in the middle")
{
    Image& image = add<Image>(*canvas, {Vec2(0.0f), Vec2(40.0f, 20.0f)});
    image.setTexture({builtin::kUiKnobTexture});
    image.setMode(ImageMode::KeepAspect);
    scene.system<UiSystem>()->layout();

    UiDrawList list;
    drawUi(*scene.system<UiSystem>(), list);

    REQUIRE(list.vertices().size() == 6);
    // Квадратная картинка в 40 x 20: 20 x 20 посередине.
    CHECK(near(list.vertices()[0].position, Vec2(10.0f, 0.0f)));
    CHECK(near(list.vertices()[2].position, Vec2(30.0f, 20.0f)));
}

TEST_CASE("Built-in sprites: white shapes in the alpha, backgrounds with slice borders")
{
    const TextureData rounded = makeRoundedSprite();
    CHECK(rounded.slice == SliceBorders{.left = 12, .top = 12, .right = 12, .bottom = 12});
    // Угол срезан, середина и край сплошные.
    CHECK(alphaAt(rounded, 0, 0) == 0);
    CHECK(alphaAt(rounded, 16, 16) == 255);
    CHECK(alphaAt(rounded, 16, 0) == 255);
    CHECK(rounded.pixels[0] == 255);
    CHECK_FALSE(rounded.sampling.mipmaps);
    CHECK(rounded.sampling.wrap == TextureWrap::Clamp);

    const TextureData field = makeFieldSprite();
    CHECK(field.slice.left == 6);
    // Углы фона поля меньше: пиксель (2, 2) уже внутри.
    CHECK(alphaAt(field, 2, 2) == 255);

    const TextureData knob = makeKnobSprite();
    CHECK(alphaAt(knob, 0, 0) == 0);
    CHECK(alphaAt(knob, 32, 32) == 255);
    CHECK(knob.slice.empty());

    const TextureData soft = makeSoftCircleSprite();
    CHECK(alphaAt(soft, 32, 32) > 250);
    CHECK(alphaAt(soft, 0, 32) == 0);
    CHECK(alphaAt(soft, 16, 32) < alphaAt(soft, 24, 32));

    for (const TextureData& icon : {makeCheckmarkSprite(), makeArrowSprite()}) {
        CHECK(std::ranges::any_of(icon.pixels, [](std::uint8_t value) {
            return value == 0;
        }));
        CHECK(alphaAt(icon, 0, 0) == 0);
    }

    // Все заготовки - встроенные ресурсы.
    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    for (const ResourceId id :
         {builtin::kUiRoundedTexture,
          builtin::kUiFieldTexture,
          builtin::kUiCheckmarkTexture,
          builtin::kUiKnobTexture,
          builtin::kUiArrowTexture,
          builtin::kUiSoftCircleTexture}) {
        CHECK(services.resources().get<TextureData>(id));
    }
}
