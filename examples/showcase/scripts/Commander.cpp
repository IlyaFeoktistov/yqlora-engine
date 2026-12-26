// Командир юнитов, как в стратегии: левая кнопка мыши (Fire) рамкой
// выделяет юнитов (узлы группы unit), щелчок - одного; правая (Aim)
// отправляет выделенных строем к точке под курсором по карте навигации.
// У выделенного виден его ребёнок "Selection Ring".

#include <yqlora/input/Input.hpp>
#include <yqlora/navigation/NavigationAgent.hpp>
#include <yqlora/navigation/NavigationWorld.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>
#include <yqlora/ui/Control.hpp>
#include <yqlora/ui/UiInputSystem.hpp>
#include <yqlora/ui/UiSystem.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace {

constexpr const char* kSelectAction = "Fire";
constexpr const char* kOrderAction = "Aim";
constexpr const char* kUnitGroup = "unit";
constexpr const char* kRingName = "Selection Ring";
// Рамка меньше этого, пиксели, - щелчок: выделяется ближайший юнит.
constexpr float kClickPixels = 6.0f;
// Щелчок выделяет юнита не дальше этого от курсора, пиксели.
constexpr float kPickPixels = 40.0f;
constexpr float kRayLength = 500.0f;

class Commander : public yqlora::Script {
public:
    YQLORA_SCRIPT(Commander)

    yqlora::NodeRef camera;
    yqlora::NodeRef frame;
    float spacing = 1.2f;

    YQLORA_FIELDS(
        field("camera", &Commander::camera).tooltip("The camera the units are seen through"),
        field("frame", &Commander::frame).tooltip("An interface control drawn as the selection frame"),
        field("spacing", &Commander::spacing).min(0.1f).tooltip("Distance between units in a formation, m")
    )

    // Выделить юнитов в прямоугольнике экрана (пиксели).
    void selectInRect(yqlora::Vec2 from, yqlora::Vec2 to);
    // Отправить выделенных строем к точке мира.
    void orderTo(yqlora::Vec3 point);

    int selectedCount() const
    {
        return static_cast<int>(m_selected.size());
    }

protected:
    void onStart() override;
    void onUpdate(float deltaSeconds) override;

private:
    const yqlora::Camera3D* view() const
    {
        return scene().find<yqlora::Camera3D>(camera);
    }

    yqlora::Vec2 screenSize() const
    {
        const auto* ui = scene().system<yqlora::UiSystem>();

        return ui ? ui->screenSize() : yqlora::Vec2(0.0f);
    }

    void showFrame(const yqlora::Vec2& from, const yqlora::Vec2& to, bool shown);
    void setSelected(std::vector<yqlora::NodeRef> units);

    std::vector<yqlora::NodeRef> m_units;
    std::vector<yqlora::NodeRef> m_selected;
    std::optional<yqlora::Vec2> m_dragFrom;
};

void Commander::onStart()
{
    std::vector<yqlora::Node*> stack{scene().root()};
    while (!stack.empty()) {
        yqlora::Node* node = stack.back();
        stack.pop_back();
        if (node->isInGroup(kUnitGroup)) {
            m_units.push_back({node->id()});
        }
        for (const auto& child : node->children()) {
            stack.push_back(child.get());
        }
    }
    setSelected({});
}

void Commander::onUpdate(float /*deltaSeconds*/)
{
    const auto* ui = scene().system<yqlora::UiInputSystem>();
    const std::optional<yqlora::Vec2> pointer = ui ? ui->pointer() : std::nullopt;
    if (!pointer) {
        return;
    }
    if (input().wasActionPressed(kSelectAction)) {
        m_dragFrom = pointer;
    }
    if (m_dragFrom) {
        showFrame(*m_dragFrom, *pointer, true);
        if (input().wasActionReleased(kSelectAction) || !input().isActionDown(kSelectAction)) {
            selectInRect(*m_dragFrom, *pointer);
            showFrame(*m_dragFrom, *pointer, false);
            m_dragFrom.reset();
        }
    }
    const yqlora::Camera3D* eye = view();
    if (!eye || !input().wasActionPressed(kOrderAction) || m_selected.empty()) {
        return;
    }
    const yqlora::Camera3D::Ray ray = eye->screenRay(*pointer, screenSize());
    if (const auto hit = physics().raycast(ray.origin, ray.direction, kRayLength)) {
        orderTo(hit->point);
    }
}

void Commander::selectInRect(yqlora::Vec2 from, yqlora::Vec2 to)
{
    const yqlora::Camera3D* eye = view();
    if (!eye) {
        return;
    }
    const yqlora::Vec2 low = glm::min(from, to);
    const yqlora::Vec2 high = glm::max(from, to);
    const bool click = glm::length(high - low) < kClickPixels;
    std::vector<yqlora::NodeRef> chosen;
    float nearest = kPickPixels;
    for (const yqlora::NodeRef& ref : m_units) {
        const auto* unit = scene().find<yqlora::Node3D>(ref);
        const auto pixel = unit ? eye->worldToScreen(unit->worldPosition(), screenSize()) : std::nullopt;
        if (!pixel) {
            continue;
        }
        if (!click && glm::all(glm::greaterThanEqual(*pixel, low)) && glm::all(glm::lessThanEqual(*pixel, high))) {
            chosen.push_back(ref);
        } else if (click && glm::length(*pixel - from) < nearest) {
            nearest = glm::length(*pixel - from);
            chosen = {ref};
        }
    }
    setSelected(std::move(chosen));
}

void Commander::orderTo(yqlora::Vec3 point)
{
    // Строй - квадрат вокруг точки, юниты по порядку выделения.
    const auto columns = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(m_selected.size()))));
    const float middle = static_cast<float>(columns - 1) * 0.5f;
    for (std::size_t i = 0; i < m_selected.size(); ++i) {
        yqlora::Node* unit = scene().find(m_selected[i]);
        auto* agent = unit ? unit->getComponent<yqlora::NavigationAgent>() : nullptr;
        if (!agent) {
            continue;
        }
        const auto index = static_cast<int>(i);
        const yqlora::Vec3 slot = point
                                  + yqlora::Vec3(
                                      (static_cast<float>(index % columns) - middle) * spacing,
                                      0.0f,
                                      (static_cast<float>(index / columns) - middle) * spacing
                                  );
        // Место строя вне карты - ближайшее на ней, а нет и его - сама точка.
        const std::optional<yqlora::Vec3> onMap = navigation().nearestPoint(slot);
        agent->setDestination(onMap.value_or(point));
    }
}

void Commander::showFrame(const yqlora::Vec2& from, const yqlora::Vec2& to, bool shown)
{
    auto* control = scene().find<yqlora::Control>(frame);
    if (!control) {
        return;
    }
    control->rectTransform().setOffsetMin(glm::min(from, to));
    control->rectTransform().setOffsetMax(glm::max(from, to));
    if (control->active() != shown) {
        control->setActive(shown);
    }
}

void Commander::setSelected(std::vector<yqlora::NodeRef> units)
{
    m_selected = std::move(units);
    for (const yqlora::NodeRef& ref : m_units) {
        yqlora::Node* unit = scene().find(ref);
        yqlora::Node* ring = unit ? unit->find(kRingName) : nullptr;
        if (ring) {
            ring->setActive(std::ranges::find(m_selected, ref) != m_selected.end());
        }
    }
}

} // namespace

YQLORA_REGISTER_SCRIPT(Commander)
    .method("selectInRect", &Commander::selectInRect, {{"from"}, {"to"}})
    .method("orderTo", &Commander::orderTo, {{"point"}})
    .method("selectedCount", &Commander::selectedCount);
