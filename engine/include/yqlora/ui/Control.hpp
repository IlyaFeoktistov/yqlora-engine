#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Rect.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/ui/RectTransform.hpp"

#include <cstdint>
#include <functional>
#include <vector>

namespace yqlora {

class UiCanvas;
class UiDrawList;
class UiSystem;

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

    // Рисует себя в list в единицах холста (list уже знает преобразование
    // элемента в пиксели экрана). Детей рисует проход интерфейса сам.
    // Свой элемент игры рисует здесь своё.
    virtual void draw(UiDrawList& list) const;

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

private:
    friend class UiSystem;

    // Минимальные размеры ветки, от листьев вверх.
    void updateMinimumSize();

    UiSystem* uiSystem() const;

    RectTransform* m_rectTransform = nullptr; // принадлежит списку компонентов узла
    Rect m_rect;
    Vec2 m_minimumSize{0.0f};
    bool m_clipChildren = false;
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

} // namespace yqlora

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
