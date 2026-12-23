#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/ui/BoxContainer.hpp>
#include <yqlora/ui/Center.hpp>
#include <yqlora/ui/Control.hpp>
#include <yqlora/ui/Grid.hpp>
#include <yqlora/ui/Margin.hpp>
#include <yqlora/ui/RowLayout.hpp>
#include <yqlora/ui/UiCanvas.hpp>
#include <yqlora/ui/UiSystem.hpp>

#include <array>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;
const Vec2 kSize{200.0f, 100.0f};

bool near(const Rect& a, const Rect& b)
{
    return math::nearlyEqual(a.position, b.position, math::kEpsilon)
           && math::nearlyEqual(a.size, b.size, math::kEpsilon);
}

// Растягивает свой элемент в onUpdate: раскладка должна успеть в том же кадре.
struct Grower final : Component {
    YQLORA_TYPE(Grower, Component)

    void onUpdate(float /*deltaSeconds*/) override
    {
        static_cast<Control*>(owner())->rectTransform().setOffsetMax(Vec2(300.0f, 50.0f));
    }
};

// Холст с постоянным размером пикселя: единица холста - пиксель экрана.
struct Fixture {
    Fixture()
    {
        registry.registerComponent<Grower>();
        canvas = &scene.createRoot<UiCanvas>();
        canvas->setScaleMode(CanvasScale::ConstantPixelSize);
    }

    UiSystem& ui()
    {
        return *scene.system<UiSystem>();
    }

    // Элемент minimum x minimum под parent (или холстом) с флагами размера.
    template <typename T = Control>
    T& add(Node* parent = nullptr, Vec2 minimum = Vec2(0.0f))
    {
        auto& control = (parent ? *parent : *canvas).addChild<T>();
        control.rectTransform().setMinSize(minimum);

        return control;
    }

    void layout(const Vec2& screen)
    {
        ui().setScreenSize(screen);
        ui().layout();
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    UiCanvas* canvas = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "UI layout: every anchor preset places the control on three screen sizes")
{
    Control& control = add();
    control.rectTransform().setOffsetMax(kSize);

    struct Expected {
        AnchorPreset preset;
        // Левый верхний угол в долях свободного места экрана; растянутая ось - нули и весь экран.
        Vec2 anchor;
        bool wideX;
        bool wideY;
    };
    const std::array<Expected, 16> expected{{
        {AnchorPreset::TopLeft, {0.0f, 0.0f}, false, false},
        {AnchorPreset::Top, {0.5f, 0.0f}, false, false},
        {AnchorPreset::TopRight, {1.0f, 0.0f}, false, false},
        {AnchorPreset::Left, {0.0f, 0.5f}, false, false},
        {AnchorPreset::Center, {0.5f, 0.5f}, false, false},
        {AnchorPreset::Right, {1.0f, 0.5f}, false, false},
        {AnchorPreset::BottomLeft, {0.0f, 1.0f}, false, false},
        {AnchorPreset::Bottom, {0.5f, 1.0f}, false, false},
        {AnchorPreset::BottomRight, {1.0f, 1.0f}, false, false},
        {AnchorPreset::LeftWide, {0.0f, 0.0f}, false, true},
        {AnchorPreset::TopWide, {0.0f, 0.0f}, true, false},
        {AnchorPreset::RightWide, {1.0f, 0.0f}, false, true},
        {AnchorPreset::BottomWide, {0.0f, 1.0f}, true, false},
        {AnchorPreset::VerticalCenterWide, {0.5f, 0.0f}, false, true},
        {AnchorPreset::HorizontalCenterWide, {0.0f, 0.5f}, true, false},
        {AnchorPreset::Full, {0.0f, 0.0f}, true, true},
    }};
    const std::array<Vec2, 3> screens{Vec2(1920.0f, 1080.0f), Vec2(1280.0f, 720.0f), Vec2(800.0f, 1200.0f)};

    for (const Expected& e : expected) {
        // Размер элемента до пресета всегда kSize: растянутая ось потом его теряет.
        control.rectTransform().setAnchorMin(Vec2(0.0f));
        control.rectTransform().setAnchorMax(Vec2(0.0f));
        control.rectTransform().setOffsetMin(Vec2(0.0f));
        control.rectTransform().setOffsetMax(kSize);
        layout(screens[0]);
        control.setAnchorPreset(e.preset);
        for (const Vec2& screen : screens) {
            CAPTURE(enumName(e.preset));
            CAPTURE(screen.x);
            layout(screen);
            const Vec2 size{e.wideX ? screen.x : kSize.x, e.wideY ? screen.y : kSize.y};
            CHECK(near(control.rect(), {(screen - size) * e.anchor, size}));
        }
    }
}

TEST_CASE_FIXTURE(Fixture, "UI layout: VBox gives the free height to expanding children by their ratio")
{
    auto& box = add<VBox>();
    box.setAnchorPreset(AnchorPreset::Full);
    box.setSeparation(10.0f);
    Control& fixed = add(&box, {50.0f, 40.0f});
    Control& single = add(&box, {20.0f, 10.0f});
    Control& doubled = add(&box, {20.0f, 10.0f});
    single.rectTransform().setVerticalExpand(true);
    doubled.rectTransform().setVerticalExpand(true);
    doubled.rectTransform().setStretchRatio(2.0f);
    // Поперёк ряда - своя ширина посередине.
    fixed.rectTransform().setHorizontalFit(SizeFit::Center);

    layout({400.0f, 300.0f});

    // 300 - 40 - 2 * 10 = 240 свободных: 80 и 160.
    CHECK(near(fixed.rect(), {{175.0f, 0.0f}, {50.0f, 40.0f}}));
    CHECK(near(single.rect(), {{0.0f, 50.0f}, {400.0f, 80.0f}}));
    CHECK(near(doubled.rect(), {{0.0f, 140.0f}, {400.0f, 160.0f}}));
}

TEST_CASE_FIXTURE(Fixture, "UI layout: a row without expanding children moves by alignment")
{
    auto& box = add<HBox>();
    box.setAnchorPreset(AnchorPreset::Full);
    box.setSeparation(0.0f);
    box.setAlignment(BoxAlignment::End);
    Control& first = add(&box, {30.0f, 10.0f});
    Control& second = add(&box, {70.0f, 10.0f});

    layout({400.0f, 100.0f});

    CHECK(first.rect().position.x == doctest::Approx(300.0f));
    CHECK(second.rect().position.x == doctest::Approx(330.0f));
}

TEST_CASE("distributeRow: a part whose share is below its minimum keeps the minimum")
{
    const std::vector<RowPart> parts{
        {.minimum = 90.0f, .expand = true, .ratio = 1.0f},
        {.minimum = 0.0f, .expand = true, .ratio = 1.0f},
        {.minimum = 10.0f, .expand = false, .ratio = 1.0f},
    };

    // 110 свободных поровну дали бы первой 55 - меньше её 90.
    const std::vector<float> sizes = distributeRow(parts, 120.0f);

    CHECK(sizes[0] == doctest::Approx(90.0f));
    CHECK(sizes[1] == doctest::Approx(20.0f));
    CHECK(sizes[2] == doctest::Approx(10.0f));
}

TEST_CASE_FIXTURE(Fixture, "UI layout: minimum sizes go up the tree through containers")
{
    auto& margin = add<Margin>();
    margin.setMarginMin({5.0f, 5.0f});
    margin.setMarginMax({5.0f, 15.0f});
    auto& box = add<HBox>(&margin);
    box.setSeparation(4.0f);
    add(&box, {30.0f, 20.0f});
    add(&box, {40.0f, 50.0f});
    auto& grid = add<Grid>(&box);
    grid.setColumns(2);
    grid.setSeparation({2.0f, 2.0f});
    add(&grid, {10.0f, 10.0f});
    add(&grid, {20.0f, 5.0f});
    add(&grid, {15.0f, 10.0f});
    // Своя минимальная ширина больше, чем нужно детям, - побеждает она.
    box.rectTransform().setMinSize({200.0f, 0.0f});
    // Элемент меньше минимума растёт вокруг точки опоры.
    margin.rectTransform().setOffsetMax({10.0f, 10.0f});
    margin.rectTransform().setPivot({0.0f, 0.0f});

    layout({1000.0f, 1000.0f});

    // Таблица: столбцы 15 и 20 через 2, строки 10 и 10 через 2.
    CHECK(grid.minimumSize() == Vec2(37.0f, 22.0f));
    CHECK(box.minimumSize() == Vec2(200.0f, 50.0f));
    CHECK(margin.minimumSize() == Vec2(210.0f, 70.0f));
    CHECK(near(margin.rect(), {{0.0f, 0.0f}, {210.0f, 70.0f}}));
    CHECK(near(box.rect(), {{5.0f, 5.0f}, {200.0f, 50.0f}}));
}

TEST_CASE_FIXTURE(Fixture, "UI layout: Grid places children by rows and Center keeps their minimum size")
{
    auto& grid = add<Grid>();
    grid.setAnchorPreset(AnchorPreset::Full);
    grid.setColumns(2);
    grid.setSeparation({0.0f, 0.0f});
    Control& a = add(&grid, {10.0f, 10.0f});
    Control& b = add(&grid, {10.0f, 10.0f});
    Control& c = add(&grid, {10.0f, 10.0f});
    b.rectTransform().setHorizontalExpand(true);
    auto& center = add<Center>(&grid);
    Control& inside = add(&center, {6.0f, 4.0f});

    layout({100.0f, 40.0f});

    CHECK(near(a.rect(), {{0.0f, 0.0f}, {10.0f, 10.0f}}));
    CHECK(near(b.rect(), {{10.0f, 0.0f}, {90.0f, 10.0f}}));
    CHECK(near(c.rect(), {{0.0f, 10.0f}, {10.0f, 10.0f}}));
    CHECK(near(center.rect(), {{10.0f, 10.0f}, {90.0f, 10.0f}}));
    CHECK(near(inside.rect(), {{52.0f, 13.0f}, {6.0f, 4.0f}}));
}

TEST_CASE_FIXTURE(Fixture, "UI layout: a control changed in onUpdate is laid out in the same frame")
{
    scene.setPlaying(true);
    Control& control = add();
    control.addComponent<Grower>();
    layout({800.0f, 600.0f});
    CHECK(control.size() == Vec2(100.0f, 100.0f));

    scene.advance(kFrame);

    CHECK(control.size() == Vec2(300.0f, 50.0f));
    CHECK_FALSE(ui().dirty());
}

TEST_CASE_FIXTURE(Fixture, "UI layout: an inactive control is skipped by its container")
{
    auto& box = add<VBox>();
    box.setSeparation(0.0f);
    add(&box, {10.0f, 10.0f});
    Control& hidden = add(&box, {10.0f, 10.0f});
    Control& last = add(&box, {10.0f, 10.0f});
    layout({100.0f, 100.0f});
    CHECK(last.rect().position.y == doctest::Approx(20.0f));

    hidden.setActive(false);
    ui().layout();

    CHECK(last.rect().position.y == doctest::Approx(10.0f));
    CHECK(box.minimumSize().y == doctest::Approx(20.0f));
}

TEST_CASE_FIXTURE(Fixture, "UI layout: the reference resolution scales 1920 x 1080 to 1280 x 720 by height")
{
    canvas->setScaleMode(CanvasScale::ReferenceResolution);
    canvas->setMatch(CanvasMatch::Height);
    Control& control = add();
    control.setAnchorPreset(AnchorPreset::BottomRight);

    layout({1280.0f, 720.0f});

    CHECK(canvas->scaleFactor() == doctest::Approx(720.0f / 1080.0f));
    CHECK(math::nearlyEqual(canvas->size(), Vec2(1920.0f, 1080.0f), math::kEpsilon));
    // В единицах холста элемент там же, где на эталонном экране; в пикселях - меньше.
    CHECK(near(control.rect(), {{1820.0f, 980.0f}, {100.0f, 100.0f}}));
    CHECK(near(control.screenRect(), {{1820.0f * 2.0f / 3.0f, 980.0f * 2.0f / 3.0f}, Vec2(200.0f / 3.0f)}));
}

TEST_CASE_FIXTURE(Fixture, "UI layout: canvases are kept by order and a nested canvas lays out on the whole screen")
{
    auto& second = canvas->addChild<UiCanvas>("Second");
    second.setScaleMode(CanvasScale::ConstantPixelSize);
    second.setOrder(-1);
    Control& control = add(&second);
    control.setAnchorPreset(AnchorPreset::Full);
    // Вложенный холст не элемент верхнего: тот его пропускает.
    Control& outer = add();
    outer.setAnchorPreset(AnchorPreset::Full);

    layout({640.0f, 480.0f});

    REQUIRE(ui().canvases().size() == 2);
    CHECK(ui().canvases()[0] == &second);
    CHECK(near(control.rect(), {{0.0f, 0.0f}, {640.0f, 480.0f}}));
    CHECK(controlsUnder(*canvas) == std::vector<Control*>{&outer});
}

TEST_CASE_FIXTURE(Fixture, "UI layout: a control keeps its rectangle settings through the scene file")
{
    Control& control = add<HBox>();
    control.setName("Bar");
    control.rectTransform().setAnchorMax({1.0f, 0.0f});
    control.rectTransform().setOffsetMin({10.0f, 20.0f});
    control.rectTransform().setHorizontalFit(SizeFit::End);
    control.rectTransform().setStretchRatio(3.0f);

    const SceneSerializer serializer(registry);
    Scene copy(services);
    REQUIRE(serializer.fromJson(copy, serializer.toJson(scene)));

    const auto* bar = dynamic_cast<const HBox*>(copy.root()->findChild("Bar"));
    REQUIRE(bar);
    CHECK(bar->rectTransform().anchorMax() == Vec2(1.0f, 0.0f));
    CHECK(bar->rectTransform().offsetMin() == Vec2(10.0f, 20.0f));
    CHECK(bar->rectTransform().horizontalFit() == SizeFit::End);
    CHECK(bar->rectTransform().stretchRatio() == doctest::Approx(3.0f));
    CHECK(bar->components().size() == 1);
}
