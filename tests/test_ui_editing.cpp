#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/ComponentSnapshot.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/SceneEditing.hpp>
#include <yqlora/editor/UiEditing.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/platform/Files.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scripting/GameModule.hpp>
#include <yqlora/text/FontData.hpp>
#include <yqlora/ui/Image.hpp>
#include <yqlora/ui/Label.hpp>
#include <yqlora/ui/UiCanvas.hpp>
#include <yqlora/ui/UiSystem.hpp>

#include <array>
#include <filesystem>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

bool near(const Rect& a, const Rect& b)
{
    return math::nearlyEqual(a.position, b.position, math::kEpsilon)
           && math::nearlyEqual(a.size, b.size, math::kEpsilon);
}

struct Fixture {
    Fixture()
    {
        Node* root = session.editing().createNode(*registry.find("UiCanvas"), nullptr);
        REQUIRE(root);
        auto* canvas = static_cast<UiCanvas*>(root);
        canvas->setScaleMode(CanvasScale::ConstantPixelSize);
        session.scene().system<UiSystem>()->setScreenSize(Vec2(800.0f, 600.0f));
        control = static_cast<Control*>(session.editing().createNode(*registry.find("Control"), canvas));
        REQUIRE(control);
        control->rectTransform().setOffsetMin({100.0f, 50.0f});
        control->rectTransform().setOffsetMax({300.0f, 150.0f});
        layout();
    }

    void layout()
    {
        session.scene().updateTransforms();
    }

    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
    Control* control = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "UI editing: a preset of anchors keeps the visible rectangle, one undo step")
{
    const Rect before = control->rect();
    REQUIRE(near(before, {{100.0f, 50.0f}, {200.0f, 100.0f}}));

    for (const AnchorPreset preset :
         {AnchorPreset::BottomRight, AnchorPreset::Full, AnchorPreset::HorizontalCenterWide}) {
        CAPTURE(enumName(preset));
        REQUIRE(setAnchorPresetKeepingRect(session, *control, preset));
        layout();
        CHECK(near(control->rect(), before));
    }
    // Растянутый на весь холст элемент растёт вместе с экраном.
    CHECK(control->rectTransform().anchorMax().x == doctest::Approx(1.0f));

    REQUIRE(session.undo());
    REQUIRE(session.undo());
    REQUIRE(session.undo());
    CHECK(control->rectTransform().anchorMin() == Vec2(0.0f));
    CHECK(control->rectTransform().offsetMax() == Vec2(300.0f, 150.0f));
}

TEST_CASE_FIXTURE(Fixture, "UI editing: a resize by a handle is one undo step")
{
    const ComponentSnapshot before(registry, control->rectTransform());
    // Перетаскивание идёт кадрами прямо по элементу, а история получает один шаг.
    for (const float step : {10.0f, 20.0f, 30.0f}) {
        const Rect dragged = draggedRect({{100.0f, 50.0f}, {200.0f, 100.0f}}, UiHandle::BottomRight, Vec2(step), {});
        applyRectEdit(*control, rectEditKeepingAnchors(*control, dragged));
    }
    REQUIRE(session.editing().commitComponentEdit(control->rectTransform(), before));
    layout();
    CHECK(near(control->rect(), {{100.0f, 50.0f}, {230.0f, 130.0f}}));

    REQUIRE(session.undo());
    layout();
    CHECK(near(control->rect(), {{100.0f, 50.0f}, {200.0f, 100.0f}}));
}

TEST_CASE("UI editing: handles snap to the grid and to edges of neighbours, edges do not cross")
{
    const Rect start{{100.0f, 100.0f}, {100.0f, 50.0f}};
    const std::array<float, 1> xEdges{250.0f};
    const UiSnapping snapping{.step = 8.0f, .distance = 6.0f, .xEdges = xEdges, .yEdges = {}};

    // Правый край в 4 единицах от соседа - к соседу; нижний - к сетке 8.
    const Rect resized = draggedRect(start, UiHandle::BottomRight, {46.0f, 3.0f}, snapping);
    CHECK(resized.max().x == doctest::Approx(250.0f));
    CHECK(resized.max().y == doctest::Approx(152.0f));
    CHECK(resized.min() == start.min());

    // Целиком: левый верхний угол к сетке, размер тот же.
    const Rect moved = draggedRect(start, UiHandle::Move, {5.0f, 5.0f}, snapping);
    CHECK(moved.position == Vec2(104.0f));
    CHECK(moved.size == start.size);

    // Левый край не уходит за правый.
    const Rect crossed = draggedRect(start, UiHandle::Left, {500.0f, 0.0f}, {});
    CHECK(crossed.size.x == doctest::Approx(0.0f));
}

TEST_CASE_FIXTURE(Fixture, "UI editing: a dropped texture makes an image of its size, a dropped font goes on a label")
{
    Node& canvas = *session.scene().root();
    Control* image = dropTexture(session, canvas, builtin::kUiKnobTexture, Vec2(400.0f, 300.0f));
    REQUIRE(image);
    layout();
    // Заготовка-ручка - 64 x 64, серединой в точке броска.
    CHECK(near(image->rect(), {{368.0f, 268.0f}, Vec2(64.0f)}));
    CHECK(static_cast<Image*>(image)->texture().id == builtin::kUiKnobTexture);
    const NodeId id = image->id();

    REQUIRE(session.undo());
    CHECK(session.scene().find(id) == nullptr);
    REQUIRE(session.redo());
    auto* again = dynamic_cast<Image*>(session.scene().find(id));
    REQUIRE(again);
    CHECK(again->texture().id == builtin::kUiKnobTexture);
    CHECK(dropTexture(session, canvas, builtin::kDefaultFont, Vec2(0.0f)) == nullptr);

    auto* label = static_cast<Label*>(session.editing().createNode(*registry.find("Label"), &canvas));
    const auto bytes = platform::readFile(std::filesystem::path(YQLORA_ASSETS_DIR) / "fonts" / "lucide.ttf");
    const ResourceId icons = services.resources().addRuntime(FontData{.bytes = *bytes, .fallbacks = {}});
    REQUIRE(dropFont(session, *label, icons));
    CHECK(label->font().id == icons);
    CHECK_FALSE(dropFont(session, *control, icons));
    REQUIRE(session.undo());
    CHECK(label->font().id == builtin::kDefaultFont);
}
