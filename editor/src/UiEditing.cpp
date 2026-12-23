#include "yqlora/editor/UiEditing.hpp"

#include "yqlora/editor/ComponentSnapshot.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/text/FontData.hpp"
#include "yqlora/ui/Image.hpp"
#include "yqlora/ui/Label.hpp"
#include "yqlora/ui/UiCanvas.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace yqlora::editor {

namespace {

// Якоря готового вида: тот же расчёт, что у Control::setAnchorPreset.
RectEdit presetAnchors(AnchorPreset preset)
{
    Control probe;
    probe.setAnchorPreset(preset);
    const RectTransform& rt = probe.rectTransform();

    return {rt.anchorMin(), rt.anchorMax(), Vec2(0.0f), Vec2(0.0f)};
}

// Значение после привязки: к ближайшему краю ближе distance, иначе к сетке.
float snapped(float value, std::span<const float> edges, const UiSnapping& snapping)
{
    float best = snapping.distance;
    float result = value;
    for (const float edge : edges) {
        if (std::abs(edge - value) < best) {
            best = std::abs(edge - value);
            result = edge;
        }
    }
    if (result == value && snapping.step > 0.0f) {
        result = std::round(value / snapping.step) * snapping.step;
    }

    return result;
}

bool moves(UiHandle handle, UiHandle a, UiHandle b, UiHandle c)
{
    return handle == a || handle == b || handle == c;
}

} // namespace

Rect parentRectOf(const Control& control)
{
    for (const Node* node = control.parent(); node; node = node->parent()) {
        if (const auto* parent = dynamic_cast<const Control*>(node)) {
            return parent->rect();
        }
        if (const auto* canvas = dynamic_cast<const UiCanvas*>(node)) {
            return {Vec2(0.0f), canvas->size()};
        }
    }

    return {};
}

RectEdit rectEditOf(const Control& control)
{
    const RectTransform& rt = control.rectTransform();

    return {rt.anchorMin(), rt.anchorMax(), rt.offsetMin(), rt.offsetMax()};
}

RectEdit rectEditFor(const Control& control, AnchorPreset preset, const Rect& rect)
{
    RectEdit edit = presetAnchors(preset);
    const Rect parent = parentRectOf(control);
    edit.offsetMin = rect.min() - (parent.position + edit.anchorMin * parent.size);
    edit.offsetMax = rect.max() - (parent.position + edit.anchorMax * parent.size);

    return edit;
}

RectEdit rectEditKeepingAnchors(const Control& control, const Rect& rect)
{
    RectEdit edit = rectEditOf(control);
    const Rect parent = parentRectOf(control);
    edit.offsetMin = rect.min() - (parent.position + edit.anchorMin * parent.size);
    edit.offsetMax = rect.max() - (parent.position + edit.anchorMax * parent.size);

    return edit;
}

void applyRectEdit(Control& control, const RectEdit& edit)
{
    RectTransform& rt = control.rectTransform();
    rt.setAnchorMin(edit.anchorMin);
    rt.setAnchorMax(edit.anchorMax);
    rt.setOffsetMin(edit.offsetMin);
    rt.setOffsetMax(edit.offsetMax);
}

Rect draggedRect(const Rect& start, UiHandle handle, const Vec2& delta, const UiSnapping& snapping)
{
    Vec2 min = start.min();
    Vec2 max = start.max();
    if (handle == UiHandle::Move) {
        // Двигается целиком: к сетке и краям тянется левый верхний угол.
        const Vec2 moved = min + delta;
        const Vec2 at(snapped(moved.x, snapping.xEdges, snapping), snapped(moved.y, snapping.yEdges, snapping));

        return {at, start.size};
    }
    if (moves(handle, UiHandle::Left, UiHandle::TopLeft, UiHandle::BottomLeft)) {
        min.x = std::min(snapped(min.x + delta.x, snapping.xEdges, snapping), max.x);
    }
    if (moves(handle, UiHandle::Right, UiHandle::TopRight, UiHandle::BottomRight)) {
        max.x = std::max(snapped(max.x + delta.x, snapping.xEdges, snapping), min.x);
    }
    if (moves(handle, UiHandle::Top, UiHandle::TopLeft, UiHandle::TopRight)) {
        min.y = std::min(snapped(min.y + delta.y, snapping.yEdges, snapping), max.y);
    }
    if (moves(handle, UiHandle::Bottom, UiHandle::BottomLeft, UiHandle::BottomRight)) {
        max.y = std::max(snapped(max.y + delta.y, snapping.yEdges, snapping), min.y);
    }

    return {min, max - min};
}

namespace {

// Свойство типа узла по имени одним шагом истории.
bool setNodeProperty(EditorSession& session, Node& node, std::string_view name, const PropertyValue& value)
{
    const TypeRegistry& registry = session.scene().services().registry();
    const TypeInfo* type = registry.find(node.typeName());
    if (!type) {
        return false;
    }
    for (const Property* property : registry.properties(*type)) {
        if (property->name() == name) {
            return session.editing().setProperty(node, *property, value);
        }
    }

    return false;
}

} // namespace

Control* dropTexture(EditorSession& session, Node& parent, ResourceId texture, const Vec2& at)
{
    const LoadedData<TextureData> data = session.resources().get<TextureData>(texture);
    if (!data) {
        return nullptr;
    }
    // Узел собирается целиком до вставки: вставка - один шаг истории, и
    // повтор после отмены вернёт его с текстурой и местом.
    auto image = std::make_unique<Image>();
    image->setTexture({texture});
    const Vec2 size(static_cast<float>(data.data->width), static_cast<float>(data.data->height));
    Rect within;
    if (const auto* control = dynamic_cast<const Control*>(&parent)) {
        within = control->rect();
    } else if (const auto* canvas = dynamic_cast<const UiCanvas*>(&parent)) {
        within = {Vec2(0.0f), canvas->size()};
    }
    // Якоря нового элемента - левый верхний угол родителя.
    const Vec2 corner = at - size * math::kHalf - within.position;
    image->rectTransform().setOffsetMin(corner);
    image->rectTransform().setOffsetMax(corner + size);

    return dynamic_cast<Control*>(session.editing().addBranch(std::move(image), &parent));
}

bool dropFont(EditorSession& session, Node& label, ResourceId font)
{
    if (!dynamic_cast<Label*>(&label) || !session.resources().get<FontData>(font)) {
        return false;
    }

    return setNodeProperty(session, label, "font", ResourceRef{font});
}

bool setAnchorPresetKeepingRect(EditorSession& session, Control& control, AnchorPreset preset)
{
    const ComponentSnapshot before(session.scene().services().registry(), control.rectTransform());
    applyRectEdit(control, rectEditFor(control, preset, control.rect()));

    return session.editing().commitComponentEdit(control.rectTransform(), before);
}

} // namespace yqlora::editor
