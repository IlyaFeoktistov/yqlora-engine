#include "yqlora/ui/Control.hpp"

#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/UiCanvas.hpp"
#include "yqlora/ui/UiInputSystem.hpp"
#include "yqlora/ui/UiStyle.hpp"
#include "yqlora/ui/UiSystem.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace yqlora {

namespace {

using math::kHalf;

struct PresetAnchors {
    Vec2 min;
    Vec2 max;
};

// По порядку AnchorPreset.
constexpr std::array<PresetAnchors, 16> kPresetAnchors{{
    {{0.0f, 0.0f}, {0.0f, 0.0f}},
    {{kHalf, 0.0f}, {kHalf, 0.0f}},
    {{1.0f, 0.0f}, {1.0f, 0.0f}},
    {{0.0f, kHalf}, {0.0f, kHalf}},
    {{kHalf, kHalf}, {kHalf, kHalf}},
    {{1.0f, kHalf}, {1.0f, kHalf}},
    {{0.0f, 1.0f}, {0.0f, 1.0f}},
    {{kHalf, 1.0f}, {kHalf, 1.0f}},
    {{1.0f, 1.0f}, {1.0f, 1.0f}},
    {{0.0f, 0.0f}, {0.0f, 1.0f}},
    {{0.0f, 0.0f}, {1.0f, 0.0f}},
    {{1.0f, 0.0f}, {1.0f, 1.0f}},
    {{0.0f, 1.0f}, {1.0f, 1.0f}},
    {{kHalf, 0.0f}, {kHalf, 1.0f}},
    {{0.0f, kHalf}, {1.0f, kHalf}},
    {{0.0f, 0.0f}, {1.0f, 1.0f}},
}};

static_assert(kPresetAnchors.size() == std::size(EnumNames<AnchorPreset>::names));

// Место по одной оси для элемента размера size: у начала, в середине или у
// конца отрезка [start, start + length].
float fitStart(SizeFit fit, float start, float length, float size)
{
    switch (fit) {
    case SizeFit::Center: return start + (length - size) * kHalf;
    case SizeFit::End: return start + length - size;
    case SizeFit::Fill:
    case SizeFit::Start: break;
    }

    return start;
}

} // namespace

Control::Control(std::string name)
    : Node(std::move(name))
{
    // Конструктор RectTransform закрыт, make_unique до него не дотянется.
    m_rectTransform = static_cast<RectTransform*>(
        &addBuiltinComponent(std::unique_ptr<RectTransform>(new RectTransform()))
    );
}

Rect Control::screenRect() const
{
    const UiCanvas* owner = canvas();
    const float scale = owner ? owner->scaleFactor() : 1.0f;

    return {m_rect.position * scale, m_rect.size * scale};
}

UiCanvas* Control::canvas() const
{
    for (Node* node = parent(); node; node = node->parent()) {
        if (auto* found = dynamic_cast<UiCanvas*>(node)) {
            return found;
        }
    }

    return nullptr;
}

void Control::setAnchorPreset(AnchorPreset preset)
{
    const RectTransform& rt = *m_rectTransform;
    // До первой раскладки размера ещё нет: берётся тот, что дают отступы.
    const Vec2 size = m_rect.size != Vec2(0.0f) ? m_rect.size : rt.offsetMax() - rt.offsetMin();
    const PresetAnchors& anchors = kPresetAnchors[static_cast<std::size_t>(preset)];
    Vec2 offsetMin(0.0f);
    Vec2 offsetMax(0.0f);
    for (int axis = 0; axis < 2; ++axis) {
        // Растянутая ось заполняет родителя, точечная держит размер вокруг якоря.
        if (anchors.min[axis] == anchors.max[axis]) {
            offsetMin[axis] = -size[axis] * anchors.min[axis];
            offsetMax[axis] = size[axis] * (1.0f - anchors.min[axis]);
        }
    }
    m_rectTransform->setAnchorMin(anchors.min);
    m_rectTransform->setAnchorMax(anchors.max);
    m_rectTransform->setOffsetMin(offsetMin);
    m_rectTransform->setOffsetMax(offsetMax);
}

Mat3 Control::localTransform() const
{
    const RectTransform& rt = *m_rectTransform;
    const Vec2 pivot = m_rect.position + m_rect.size * rt.pivot();
    const float angle = glm::radians(rt.rotationDegrees());
    const float cosine = std::cos(angle);
    const float sine = std::sin(angle);
    // Столбцы glm: поворот по часовой стрелке при оси Y вниз, затем масштаб.
    const Mat3 turn(
        cosine * rt.scale().x,
        sine * rt.scale().x,
        0.0f,
        -sine * rt.scale().y,
        cosine * rt.scale().y,
        0.0f,
        0.0f,
        0.0f,
        1.0f
    );
    const Vec2 shift = pivot - Vec2(turn * Vec3(pivot, 1.0f));
    Mat3 result = turn;
    result[2] = Vec3(shift, 1.0f);

    return result;
}

void Control::draw(UiDrawList& /*list*/) const
{
}

const UiTheme& Control::theme() const
{
    // Темы от элемента к корню, затем наоборот: ближняя ложится последней.
    std::vector<ResourceId> chain;
    for (const Node* node = this; node; node = node->parent()) {
        if (const auto* control = dynamic_cast<const Control*>(node); control && control->m_theme.id != 0) {
            chain.push_back(control->m_theme.id);
        } else if (const auto* canvas = dynamic_cast<const UiCanvas*>(node); canvas && canvas->theme().id != 0) {
            chain.push_back(canvas->theme().id);
        }
    }
    UiSystem* system = uiSystem();
    if (chain.empty() || !system) {
        return defaultUiTheme();
    }
    std::ranges::reverse(chain);

    return system->theme(chain);
}

void Control::setDisabled(bool disabled)
{
    if (m_disabled == disabled) {
        return;
    }
    m_disabled = disabled;
    if (disabled && m_focused) {
        if (UiInputSystem* input = scene() ? scene()->system<UiInputSystem>() : nullptr) {
            input->setFocus(nullptr);
        }
    }
    onStateChanged();
}

bool Control::grabFocus()
{
    UiInputSystem* input = scene() ? scene()->system<UiInputSystem>() : nullptr;
    if (!input || !m_focusable || m_disabled) {
        return false;
    }
    input->setFocus(this);

    return m_focused;
}

void Control::invalidateLayout()
{
    if (UiSystem* system = uiSystem()) {
        system->invalidate();
    }
}

void Control::layoutChildren()
{
    forEachChildControl([this](Control& child) {
        arrange(child, anchoredRect(child, m_rect));
    });
}

void Control::arrange(Control& child, const Rect& rect)
{
    child.m_rect = rect;
    child.layoutChildren();
}

void Control::forEachChildControl(const std::function<void(Control&)>& visit) const
{
    forEachControlUnder(*this, visit);
}

void Control::updateMinimumSize()
{
    forEachChildControl([](Control& child) {
        child.updateMinimumSize();
    });
    m_minimumSize = glm::max(m_rectTransform->minSize(), contentMinimumSize());
}

void Control::onParentChanged()
{
    invalidateLayout();
}

void Control::onEnterScene()
{
    invalidateLayout();
}

void Control::onExitScene()
{
    invalidateLayout();
}

UiSystem* Control::uiSystem() const
{
    return scene() ? scene()->system<UiSystem>() : nullptr;
}

Rect anchoredRect(const Control& control, const Rect& parent)
{
    const RectTransform& rt = control.rectTransform();
    const Vec2 min = parent.position + rt.anchorMin() * parent.size + rt.offsetMin();
    const Vec2 max = parent.position + rt.anchorMax() * parent.size + rt.offsetMax();
    Rect rect{min, max - min};
    for (int axis = 0; axis < 2; ++axis) {
        const float minimum = control.minimumSize()[axis];
        if (rect.size[axis] < minimum) {
            rect.position[axis] -= (minimum - rect.size[axis]) * rt.pivot()[axis];
            rect.size[axis] = minimum;
        }
    }

    return rect;
}

Rect fittedRect(const Control& control, const Rect& slot)
{
    const RectTransform& rt = control.rectTransform();
    const std::array<SizeFit, 2> fits{rt.horizontalFit(), rt.verticalFit()};
    Rect rect;
    for (int axis = 0; axis < 2; ++axis) {
        const SizeFit fit = fits[static_cast<std::size_t>(axis)];
        const float minimum = control.minimumSize()[axis];
        rect.size[axis] = fit == SizeFit::Fill ? std::max(slot.size[axis], minimum) : minimum;
        rect.position[axis] = fitStart(fit, slot.position[axis], slot.size[axis], rect.size[axis]);
    }

    return rect;
}

void forEachControlUnder(const Node& node, const std::function<void(Control&)>& visit)
{
    for (const auto& child : node.children()) {
        if (!child->activeInHierarchy() || dynamic_cast<const UiCanvas*>(child.get())) {
            continue;
        }
        if (auto* control = dynamic_cast<Control*>(child.get())) {
            visit(*control);
        } else {
            forEachControlUnder(*child, visit);
        }
    }
}

namespace {

void collectBranch(const Node& node, std::vector<Control*>& out)
{
    forEachControlUnder(node, [&](Control& control) {
        out.push_back(&control);
        collectBranch(control, out);
    });
}

} // namespace

std::vector<Control*> controlsInBranch(const Node& node)
{
    std::vector<Control*> controls;
    collectBranch(node, controls);

    return controls;
}

std::vector<Control*> controlsUnder(const Node& node)
{
    std::vector<Control*> controls;
    forEachControlUnder(node, [&](Control& control) {
        controls.push_back(&control);
    });

    return controls;
}

} // namespace yqlora
