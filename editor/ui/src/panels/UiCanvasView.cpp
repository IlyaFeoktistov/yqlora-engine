#include "yqlora/editor/ui/panels/UiCanvasView.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/core/EditorHost.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"
#include "yqlora/editor/ui/widgets/DragDrop.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/render/FrameExtract.hpp"
#include "yqlora/render/Renderer.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/text/FontData.hpp"
#include "yqlora/ui/Container.hpp"
#include "yqlora/ui/UiCanvas.hpp"
#include "yqlora/ui/UiInputSystem.hpp"
#include "yqlora/ui/UiSystem.hpp"

#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace yqlora::editor {

namespace {

// Ручка - квадрат этой стороны в пикселях окна; за ручку берутся чуть дальше.
constexpr float kHandleSize = 7.0f;
constexpr float kHandleReach = 6.0f;
// К краям соседей привязывает ближе этих пикселей окна; сетка - пиксель холста.
constexpr float kSnapPixels = 6.0f;
constexpr float kGridStep = 1.0f;
constexpr float kOutlineWidth = 1.0f;
constexpr float kSelectedWidth = 2.0f;
// Метка якоря - треугольник остриём в точке якоря.
constexpr float kAnchorSize = 5.0f;
constexpr float kAnchorHeight = 10.0f;
using math::kHalf;
constexpr const char* kAnchorMenu = "UiAnchors";
constexpr float kPercent = 100.0f;

// Ручки по порядку UiHandle (кроме Move) и их доли прямоугольника.
struct HandlePoint {
    UiHandle handle;
    Vec2 at;
    ImGuiMouseCursor cursor;
};

constexpr std::array<HandlePoint, 8> kHandles{{
    {UiHandle::Left, {0.0f, kHalf}, ImGuiMouseCursor_ResizeEW},
    {UiHandle::Right, {1.0f, kHalf}, ImGuiMouseCursor_ResizeEW},
    {UiHandle::Top, {kHalf, 0.0f}, ImGuiMouseCursor_ResizeNS},
    {UiHandle::Bottom, {kHalf, 1.0f}, ImGuiMouseCursor_ResizeNS},
    {UiHandle::TopLeft, {0.0f, 0.0f}, ImGuiMouseCursor_ResizeNWSE},
    {UiHandle::TopRight, {1.0f, 0.0f}, ImGuiMouseCursor_ResizeNESW},
    {UiHandle::BottomLeft, {0.0f, 1.0f}, ImGuiMouseCursor_ResizeNESW},
    {UiHandle::BottomRight, {1.0f, 1.0f}, ImGuiMouseCursor_ResizeNWSE},
}};

ImVec2 toImVec(const Vec2& value)
{
    return {value.x, value.y};
}

Vec2 toVec(const ImVec2& value)
{
    return {value.x, value.y};
}

// Элемент правит раскладку своим прямоугольником, а не контейнер за него.
bool movable(const Control& control)
{
    return !dynamic_cast<const Container*>(control.parent());
}

} // namespace

// Где картинка холста в окне: угол и пикселей окна на пиксель экрана интерфейса.
struct UiCanvasView::Placement {
    Vec2 offset{0.0f};
    float scale = 1.0f;

    Vec2 toWindow(const Vec2& screen) const
    {
        return offset + screen * scale;
    }

    Vec2 toScreen(const Vec2& window) const
    {
        return (window - offset) / scale;
    }

    // Точка элемента (единицы холста) в окне.
    Vec2 corner(const Control& control, const Vec2& fraction) const
    {
        const Rect& rect = control.rect();

        return toWindow(math::transformPoint(controlToScreen(control), rect.position + rect.size * fraction));
    }
};

void UiCanvasView::draw(EditorContext& context, UiCanvas& canvas, const ImVec2& origin, const ImVec2& size)
{
    Scene& scene = context.session.scene();
    UiSystem* ui = scene.system<UiSystem>();
    ImDrawList& list = *ImGui::GetWindowDrawList();
    list.AddRectFilled(
        origin,
        ImVec2(origin.x + size.x, origin.y + size.y),
        toImU32(context.theme.colors().viewportBackground)
    );
    if (!ui) {
        return;
    }
    ui->layout();
    const Vec2 screen = glm::max(ui->screenSize(), Vec2(1.0f));
    const Vec2 panel = toVec(size);
    // Колесо и средняя кнопка - по всей панели, и там, где экрана не видно.
    const bool panelHovered = ImGui::IsWindowHovered()
                              && ImGui::IsMouseHoveringRect(origin, ImVec2(origin.x + size.x, origin.y + size.y));
    handleView(panel, screen, toVec(origin), panelHovered);

    const CanvasPlacement view = m_viewport.placement(panel, screen);
    const Placement placement{toVec(origin) + view.offset, view.scale};
    const CanvasVisibleArea area = visibleArea(view, panel, screen);
    bool hovered = false;
    if (area.size.x >= 1.0f && area.size.y >= 1.0f && m_view.resize(context.host.renderer(), toImVec(area.size))) {
        ImGui::SetCursorScreenPos(toImVec(toVec(origin) + area.origin));
        m_view.image(toImVec(area.size));
        hovered = ImGui::IsItemHovered();
        acceptDrop(context, canvas, placement);
        FrameData frame;
        extractUi(scene, frame);
        placeUiFrame(frame.ui, view, area);
        m_view.render(context.host.renderer(), frame);
    }

    handleMouse(context, canvas, placement, hovered);
    drawOverlay(context, canvas, placement);
    drawZoom(panel, screen, origin);
    drawAnchorMenu(context);
}

void UiCanvasView::handleView(const Vec2& panel, const Vec2& screen, const Vec2& origin, bool hovered)
{
    const ImGuiIO& io = ImGui::GetIO();
    if (hovered && io.MouseWheel != 0.0f) {
        m_viewport.zoomAt(toVec(io.MousePos) - origin, std::pow(kCanvasZoomStep, io.MouseWheel), panel, screen);
    }
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Middle)) {
        m_panning = true;
    }
    if (m_panning) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Middle)) {
            m_viewport.pan(toVec(io.MouseDelta), panel, screen);
        } else {
            m_panning = false;
        }
    }
    if (hovered && ImGui::IsKeyPressed(ImGuiKey_Home, false)) {
        m_viewport.fit();
    }
}

void UiCanvasView::drawZoom(const Vec2& panel, const Vec2& screen, const ImVec2& origin)
{
    const ImGuiStyle& style = ImGui::GetStyle();
    const int percent = static_cast<int>(std::round(m_viewport.zoom(panel, screen) * kPercent));
    const std::string label = std::to_string(percent) + "%";
    const std::string fit = tr("editor.ui.fitView");
    const float height = ImGui::GetFrameHeight();
    ImGui::SetCursorScreenPos(
        ImVec2(origin.x + style.WindowPadding.x, origin.y + panel.y - height - style.WindowPadding.y)
    );
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label.c_str());
    ImGui::SameLine();
    ImGui::BeginDisabled(m_viewport.fitted());
    if (ImGui::SmallButton(fit.c_str())) {
        m_viewport.fit();
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("editor.ui.fitViewTip").c_str());
}

void UiCanvasView::drawOverlay(EditorContext& context, UiCanvas& canvas, const Placement& placement)
{
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const EditorColors& colors = context.theme.colors();
    const std::vector<Control*> controls = controlsInBranch(canvas);
    const auto* selected = dynamic_cast<const Control*>(context.session.selectedNode());
    for (const Control* control : controls) {
        const std::array<ImVec2, 4> corners{
            toImVec(placement.corner(*control, {0.0f, 0.0f})),
            toImVec(placement.corner(*control, {1.0f, 0.0f})),
            toImVec(placement.corner(*control, {1.0f, 1.0f})),
            toImVec(placement.corner(*control, {0.0f, 1.0f})),
        };
        const bool isSelected = control == selected;
        list.AddPolyline(
            corners.data(),
            static_cast<int>(corners.size()),
            toImU32(isSelected ? colors.selectionOutline : colors.uiOutline),
            ImDrawFlags_Closed,
            isSelected ? kSelectedWidth : kOutlineWidth
        );
    }
    if (!selected || selected->canvas() != &canvas) {
        return;
    }
    if (movable(*selected)) {
        for (const HandlePoint& handle : kHandles) {
            const Vec2 at = placement.corner(*selected, handle.at);
            list.AddRectFilled(
                toImVec(at - Vec2(kHandleSize * kHalf)),
                toImVec(at + Vec2(kHandleSize * kHalf)),
                toImU32(colors.selectionOutline)
            );
        }
    }
    // Якоря - треугольники в точках прямоугольника родителя.
    const Rect parent = parentRectOf(*selected);
    const float canvasScale = canvas.scaleFactor();
    const RectTransform& rt = selected->rectTransform();
    for (const Vec2& anchor :
         {rt.anchorMin(),
          rt.anchorMax(),
          Vec2(rt.anchorMin().x, rt.anchorMax().y),
          Vec2(rt.anchorMax().x, rt.anchorMin().y)}) {
        const Vec2 at = placement.toWindow((parent.position + parent.size * anchor) * canvasScale);
        list.AddTriangleFilled(
            toImVec(at),
            toImVec(at + Vec2(-kAnchorSize, -kAnchorHeight)),
            toImVec(at + Vec2(kAnchorSize, -kAnchorHeight)),
            toImU32(colors.uiAnchor)
        );
    }
}

void UiCanvasView::handleMouse(EditorContext& context, UiCanvas& canvas, const Placement& placement, bool hovered)
{
    EditorSession& session = context.session;
    const Vec2 mouse = toVec(ImGui::GetMousePos());
    auto* selected = dynamic_cast<Control*>(session.selectedNode());
    if (selected && selected->canvas() != &canvas) {
        selected = nullptr;
    }

    if (m_drag) {
        auto* control = dynamic_cast<Control*>(session.scene().find(m_drag->control));
        if (!control) {
            m_drag.reset();

            return;
        }
        const float unitsPerPixel = 1.0f / (placement.scale * canvas.scaleFactor());
        const Vec2 delta = (mouse - toVec(m_drag->start)) * unitsPerPixel;
        // Привязка к краям соседей и родителя.
        std::vector<float> xEdges;
        std::vector<float> yEdges;
        const Rect parent = parentRectOf(*control);
        for (const float x : {parent.min().x, parent.center().x, parent.max().x}) {
            xEdges.push_back(x);
        }
        for (const float y : {parent.min().y, parent.center().y, parent.max().y}) {
            yEdges.push_back(y);
        }
        forEachControlUnder(*control->parent(), [&](Control& sibling) {
            if (&sibling != control) {
                xEdges.insert(xEdges.end(), {sibling.rect().min().x, sibling.rect().max().x});
                yEdges.insert(yEdges.end(), {sibling.rect().min().y, sibling.rect().max().y});
            }
        });
        const UiSnapping
            snapping{.step = kGridStep, .distance = kSnapPixels * unitsPerPixel, .xEdges = xEdges, .yEdges = yEdges};
        applyRectEdit(
            *control,
            rectEditKeepingAnchors(*control, draggedRect(m_drag->startRect, m_drag->handle, delta, snapping))
        );
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            session.editing().commitComponentEdit(control->rectTransform(), *m_drag->before);
            m_drag.reset();
        }

        return;
    }
    if (!hovered) {
        return;
    }
    // Ручка под курсором выбранного элемента.
    std::optional<UiHandle> overHandle;
    if (selected && movable(*selected)) {
        for (const HandlePoint& handle : kHandles) {
            if (glm::length(placement.corner(*selected, handle.at) - mouse) <= kHandleReach) {
                overHandle = handle.handle;
                ImGui::SetMouseCursor(handle.cursor);
            }
        }
    }
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && selected) {
        m_menuControl = selected->id();
        ImGui::OpenPopup(kAnchorMenu);
    }
    if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        return;
    }
    Control* target = selected;
    UiHandle handle = overHandle.value_or(UiHandle::Move);
    if (!overHandle) {
        // Верхний элемент под курсором, любой, даже тот, что пропускает указатель игры.
        const std::vector<Control*> controls = controlsInBranch(canvas);
        target = nullptr;
        const Vec2 screen = placement.toScreen(mouse);
        for (Control* control : controls) {
            if (control->rect().contains(screenToControl(*control, screen))) {
                target = control;
            }
        }
        if (!target) {
            session.selection().select(canvas.id());

            return;
        }
        session.selection().select(target->id());
    }
    if (target && movable(*target)) {
        m_drag = Drag{
            .control = target->id(),
            .handle = handle,
            .start = toImVec(mouse),
            .startRect = target->rect(),
            .before = std::make_unique<ComponentSnapshot>(
                session.scene().services().registry(),
                target->rectTransform()
            ),
        };
    }
}

void UiCanvasView::drawAnchorMenu(EditorContext& context)
{
    if (!ImGui::BeginPopup(kAnchorMenu)) {
        return;
    }
    ImGui::TextDisabled("%s", tr("editor.ui.anchors").c_str());
    auto* control = dynamic_cast<Control*>(context.session.scene().find(m_menuControl));
    for (std::size_t i = 0; control && i < std::size(EnumNames<AnchorPreset>::names); ++i) {
        const std::string_view name = EnumNames<AnchorPreset>::names[i];
        if (ImGui::MenuItem(trOr("enum." + std::string(name), name).c_str())) {
            setAnchorPresetKeepingRect(context.session, *control, static_cast<AnchorPreset>(i));
        }
    }
    ImGui::EndPopup();
}

void UiCanvasView::acceptDrop(EditorContext& context, UiCanvas& canvas, const Placement& placement)
{
    const auto dropped = acceptResourceDrop();
    if (!dropped) {
        return;
    }
    EditorSession& session = context.session;
    const Vec2 screen = placement.toScreen(toVec(ImGui::GetMousePos()));
    const std::string_view kind = session.resources().loadedKind(*dropped);
    if (kind == FontData::kResourceKind) {
        const std::vector<Control*> controls = controlsInBranch(canvas);
        for (auto it = controls.rbegin(); it != controls.rend(); ++it) {
            if ((*it)->rect().contains(screenToControl(**it, screen)) && dropFont(session, **it, *dropped)) {
                return;
            }
        }

        return;
    }
    if (kind == TextureData::kResourceKind) {
        // В выбранный элемент этого холста, иначе прямо в холст.
        auto* selected = dynamic_cast<Control*>(session.selectedNode());
        Node& parent = selected && selected->canvas() == &canvas ? static_cast<Node&>(*selected) : canvas;
        dropTexture(session, parent, *dropped, screen / canvas.scaleFactor());
    }
}

} // namespace yqlora::editor
