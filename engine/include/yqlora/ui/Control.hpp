#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/input/Key.hpp"
#include "yqlora/math/Rect.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/ui/RectTransform.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <string_view>
#include <vector>

namespace yqlora {

class UiCanvas;
class UiDrawList;
class UiInputSystem;
class UiSystem;
struct UiTheme;

// Кто получает указатель над элементом. Stop - элемент, и под ним (в игре
// тоже) щелчок уже не виден; Pass - элемент, а затем и те, что под ним;
// Ignore - указатель проходит сквозь элемент.
enum class PointerFilter : std::uint8_t {
    Stop,
    Pass,
    Ignore,
};

// Направление перехода фокуса.
enum class FocusDirection : std::uint8_t {
    Up,
    Down,
    Left,
    Right,
};

// Действие интерфейса, которое получает элемент в фокусе (действия ввода
// UiUp ... UiCancel).
enum class UiAction : std::uint8_t {
    Up,
    Down,
    Left,
    Right,
    Accept,
    Cancel,
};

// Готовые якоря: углы, середины краёв и центр держат размер элемента,
// Wide растягивают его вдоль края или через середину, Full - на всего
// родителя.
enum class AnchorPreset : std::uint8_t {
    TopLeft,
    Top,
    TopRight,
    Left,
    Center,
    Right,
    BottomLeft,
    Bottom,
    BottomRight,
    LeftWide,
    TopWide,
    RightWide,
    BottomWide,
    VerticalCenterWide,
    HorizontalCenterWide,
    Full,
};

// Элемент интерфейса игрока: прямоугольник на холсте (UiCanvas), который
// раскладывает UiSystem. Где он стоит относительно родителя, задаёт
// встроенный RectTransform; родитель - ближайший предок-Control, а у
// верхних элементов - холст. Элемент вне холста не раскладывается.
//
// Сам Control ничего не рисует: это пустой прямоугольник, к которому
// привязывают детей. Рисуют и принимают ввод его наследники.
class YQLORA_API Control : public Node {
public:
    explicit Control(std::string name = "Control");

    YQLORA_TYPE(Control, Node)

    RectTransform& rectTransform()
    {
        return *m_rectTransform;
    }

    const RectTransform& rectTransform() const
    {
        return *m_rectTransform;
    }

    // Прямоугольник после последней раскладки, в единицах холста от его
    // левого верхнего угла; без поворота и масштаба RectTransform.
    const Rect& rect() const
    {
        return m_rect;
    }

    Vec2 position() const
    {
        return m_rect.position;
    }

    Vec2 size() const
    {
        return m_rect.size;
    }

    // Прямоугольник в пикселях экрана: rect с масштабом холста.
    Rect screenRect() const;

    // Минимальный размер после последней раскладки: больший из minSize и
    // того, что требует содержимое.
    const Vec2& minimumSize() const
    {
        return m_minimumSize;
    }

    // Холст, на котором элемент; nullptr вне холста.
    UiCanvas* canvas() const;

    // Ставит готовые якоря и подбирает отступы так, чтобы элемент сохранил
    // нынешний размер (у растянутых осей - заполнил родителя).
    void setAnchorPreset(AnchorPreset preset);

    // Раскладка холста устарела: изменилось то, от чего зависят размеры.
    // Наследники зовут из своих сеттеров.
    void invalidateLayout();

    // Дети рисуются только внутри прямоугольника элемента (у повёрнутого -
    // внутри его ограничивающего прямоугольника на экране): списки, окна
    // с прокруткой.
    bool clipChildren() const
    {
        return m_clipChildren;
    }

    void setClipChildren(bool clip)
    {
        m_clipChildren = clip;
    }

    // Поворот и масштаб RectTransform вокруг точки опоры, в единицах холста:
    // так элемент и его дети переходят из разложенного места в видимое.
    Mat3 localTransform() const;

    // Выключенный элемент виден (тусклым), но не получает ни указатель, ни
    // фокус, ни действия.
    bool disabled() const
    {
        return m_disabled;
    }

    void setDisabled(bool disabled);

    PointerFilter pointerFilter() const
    {
        return m_pointerFilter;
    }

    void setPointerFilter(PointerFilter filter)
    {
        m_pointerFilter = filter;
    }

    // Элемент принимает фокус: щелчком и переходом клавишами и геймпадом.
    bool focusable() const
    {
        return m_focusable;
    }

    void setFocusable(bool focusable)
    {
        m_focusable = focusable;
    }

    // Сосед, к которому переходит фокус в направлении direction; пустая
    // ссылка - ближайший в ту сторону на экране.
    NodeRef focusNeighbour(FocusDirection direction) const
    {
        return m_focusNeighbours[static_cast<std::size_t>(direction)];
    }

    void setFocusNeighbour(FocusDirection direction, NodeRef neighbour)
    {
        m_focusNeighbours[static_cast<std::size_t>(direction)] = neighbour;
    }

    // Для инспектора и файла сцены: по одному свойству на направление.
    NodeRef focusUp() const
    {
        return focusNeighbour(FocusDirection::Up);
    }

    NodeRef focusDown() const
    {
        return focusNeighbour(FocusDirection::Down);
    }

    NodeRef focusLeft() const
    {
        return focusNeighbour(FocusDirection::Left);
    }

    NodeRef focusRight() const
    {
        return focusNeighbour(FocusDirection::Right);
    }

    void setFocusUp(NodeRef neighbour)
    {
        setFocusNeighbour(FocusDirection::Up, neighbour);
    }

    void setFocusDown(NodeRef neighbour)
    {
        setFocusNeighbour(FocusDirection::Down, neighbour);
    }

    void setFocusLeft(NodeRef neighbour)
    {
        setFocusNeighbour(FocusDirection::Left, neighbour);
    }

    void setFocusRight(NodeRef neighbour)
    {
        setFocusNeighbour(FocusDirection::Right, neighbour);
    }

    // Ставит фокус на элемент (см. UiInputSystem::setFocus); false, если
    // элемент фокус не принимает или он вне сцены.
    bool grabFocus();

    // Состояния, которые ведёт UiInputSystem: указатель над элементом,
    // элемент зажат (нажат на нём и ещё не отпущен), элемент в фокусе.
    bool hovered() const
    {
        return m_hovered;
    }

    bool pressed() const
    {
        return m_pressed;
    }

    bool focused() const
    {
        return m_focused;
    }

    // Тема, которой элемент рисуется: тема по умолчанию, поверх неё темы
    // холста и предков, ближняя - последней, и своя тема элемента.
    const UiTheme& theme() const;

    // Своя тема элемента и всего под ним; пусто - как у предков.
    ResourceRef themeOverride() const
    {
        return m_theme;
    }

    void setThemeOverride(ResourceRef theme)
    {
        m_theme = theme;
        invalidateLayout();
    }

    // Фокус пришёл к элементу или ушёл от него; указатель вошёл в элемент
    // или вышел из него. Из кода и постоянными подписчиками в инспекторе.
    Event<> onFocusEntered;
    Event<> onFocusExited;
    Event<> onPointerEntered;
    Event<> onPointerExited;

    // Рисует себя в list в единицах холста (list уже знает преобразование
    // элемента в пиксели экрана). Детей рисует проход интерфейса сам.
    // Свой элемент игры рисует здесь своё.
    virtual void draw(UiDrawList& list) const;

    // Рисует поверх своих детей, вне их обрезки (полосы прокрутки).
    virtual void drawOverChildren(UiDrawList& /*list*/) const
    {
    }

    // Рисует поверх всего интерфейса, после всех холстов и без обрезки:
    // раскрытый список. Пока элемент держит всплывающее окно
    // (UiInputSystem::openPopup), указатель сначала идёт ему.
    virtual void drawOverlay(UiDrawList& /*list*/) const
    {
    }

protected:
    // Сколько места нужно содержимому: детям контейнера, тексту. Дети к
    // этому моменту уже знают свой minimumSize.
    virtual Vec2 contentMinimumSize() const
    {
        return Vec2(0.0f);
    }

    // Ставит прямоугольники детей в свой прямоугольник. Обычный элемент
    // ставит их по якорям, контейнер - по своим правилам.
    virtual void layoutChildren();

    // Ставит ребёнку прямоугольник и раскладывает его детей.
    static void arrange(Control& child, const Rect& rect);

    // Обходит детей-элементов: прямых и под узлами, которые не элементы;
    // неактивные и вложенные холсты со всем, что под ними, пропускает.
    void forEachChildControl(const std::function<void(Control&)>& visit) const;

    void onParentChanged() override;
    void onEnterScene() override;
    void onExitScene() override;

    // Ввод от UiInputSystem. Положения - в единицах холста, как rect(), с
    // учётом поворота и масштаба. Вернуть true - элемент забрал ввод:
    // нажатая кнопка мыши остаётся за ним до отпускания (pointerUp придёт
    // и вне его), а игра её не видит.
    virtual bool onPointerDown(MouseButton /*button*/, const Vec2& /*position*/)
    {
        return false;
    }

    // inside - отпущена над элементом: так кнопка отличает щелчок от увода.
    virtual void onPointerUp(MouseButton /*button*/, const Vec2& /*position*/, bool /*inside*/)
    {
    }

    // Указатель сдвинулся над элементом или, пока кнопка за ним, где угодно.
    virtual void onPointerMove(const Vec2& /*position*/)
    {
    }

    // Колесо над элементом или его потомком: не взял - идёт к родителю.
    virtual bool onWheel(float /*delta*/)
    {
        return false;
    }

    // Элемент в фокусе получил действие интерфейса; false у направления -
    // фокус уходит к соседу.
    virtual bool onUiAction(UiAction /*action*/)
    {
        return false;
    }

    // Элемент в фокусе принимает текст: пока он в фокусе, клавиатура вся
    // его (onKey, onText), а окно включает ввод текста с IME.
    virtual bool wantsText() const
    {
        return false;
    }

    virtual void onText(std::string_view /*text*/)
    {
    }

    virtual void onKey(Key /*key*/)
    {
    }

    // Указатель, пока элемент держит всплывающее окно: нажатие где угодно
    // (positions - в единицах элемента). Вернуть false - нажатие мимо окна:
    // окно закрывается, а нажатие не идёт дальше.
    virtual bool onPopupPointerDown(MouseButton /*button*/, const Vec2& /*position*/)
    {
        return false;
    }

    virtual void onPopupPointerMove(const Vec2& /*position*/)
    {
    }

    // Окно закрыли снаружи (щелчок мимо, элемент потерял фокус).
    virtual void onPopupClosed()
    {
    }

    // hovered, pressed или focused изменились: внешний вид по состоянию.
    virtual void onStateChanged()
    {
    }

private:
    friend class UiSystem;
    friend class UiInputSystem;

    // Минимальные размеры ветки, от листьев вверх.
    void updateMinimumSize();

    UiSystem* uiSystem() const;

    RectTransform* m_rectTransform = nullptr; // принадлежит списку компонентов узла
    Rect m_rect;
    Vec2 m_minimumSize{0.0f};
    bool m_clipChildren = false;
    // Пустой элемент - обычно корень раскладки на весь экран: он не должен
    // забирать щелчки у игры. Поверхности (панель, картинка) ставят Stop.
    PointerFilter m_pointerFilter = PointerFilter::Ignore;
    bool m_focusable = false;
    bool m_disabled = false;
    ResourceRef m_theme{};
    std::array<NodeRef, 4> m_focusNeighbours{};
    bool m_hovered = false;
    bool m_pressed = false;
    bool m_focused = false;
};

// Прямоугольник элемента по якорям и отступам в прямоугольнике родителя
// parent, не меньше его minimumSize (растёт вокруг pivot).
YQLORA_API Rect anchoredRect(const Control& control, const Rect& parent);

// Прямоугольник элемента в месте slot по флагам SizeFit по каждой оси.
YQLORA_API Rect fittedRect(const Control& control, const Rect& slot);

// Обходит элементы, для которых node - родитель в раскладке (см.
// Control::forEachChildControl).
YQLORA_API void forEachControlUnder(const Node& node, const std::function<void(Control&)>& visit);

// Те же элементы списком, по порядку дерева.
YQLORA_API std::vector<Control*> controlsUnder(const Node& node);

// Все элементы ветки под node (без вложенных холстов) в порядке рисования:
// родитель раньше детей.
YQLORA_API std::vector<Control*> controlsInBranch(const Node& node);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::PointerFilter, "Stop", "Pass", "Ignore")
YQLORA_ENUM_NAMES(yqlora::FocusDirection, "Up", "Down", "Left", "Right")

YQLORA_ENUM_NAMES(
    yqlora::AnchorPreset,
    "TopLeft",
    "Top",
    "TopRight",
    "Left",
    "Center",
    "Right",
    "BottomLeft",
    "Bottom",
    "BottomRight",
    "LeftWide",
    "TopWide",
    "RightWide",
    "BottomWide",
    "VerticalCenterWide",
    "HorizontalCenterWide",
    "Full"
)
