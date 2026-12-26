# Враг, который патрулирует и преследует

[English version](enemy-ai.md)

Стражник, который ходит между двумя постами, замечает игрока перед собой
(на краю поля зрения - дольше), бежит к нему и бьёт, обыскивает место, где
игрока видели последний раз, поворачивается на шум и возвращается к
обходу, когда больше ничего не осталось. Как это устроено внутри - в
[архитектуре ИИ](../architecture/ai.ru.md).

Начинается там, где кончаются [персонажи, которые обходят
препятствия](navigation.ru.md): уровень с запечённой картой навигации и
персонаж с `CharacterController`, `CharacterAnimator` и `NavigationAgent`.

## 1. Дерево

1. В **Файлах** выберите **Создать > Дерево поведения**, назовите его
   `Guard`. Новое дерево - последовательность с одним ожиданием.
2. Выберите узел стражника и добавьте ему `BehaviorAgent`; перетащите
   `Guard.ybehavior` в его `tree`. Панель **Дерево поведения** (вкладка
   рядом с Файлами) показывает дерево выбранного агента.
3. Добавьте ключи доски в панели: `postA` и `postB` (`Vector3`, точки
   обхода, вводятся числами), `target` (`Node`), `lastSeen` и `heard`
   (`Vector3`).

Дерево решает `tickRate` (10) раз в секунду; ходьба и повороты всё равно
плавные: они идут каждый кадр.

## 2. Обход

Замените корень на `Selector` (удалите последовательность, **Добавить
корень**): выбор каждый тик пробует детей с первого, поэтому ветки выше
перехватывают обход, как только могут. Его последний ребёнок - обход,
`Sequence`:

- `MoveTo` с `target` = `postA`, `Wait` 2 секунды,
- `MoveTo` с `target` = `postB`, `Wait` 2 секунды.

Узлы перетаскивают мышью: на узел, который берёт детей, - внутрь, на
другой - перед ним. Нажмите Play: стражник ходит по кругу.

## 3. Глаза

1. Добавьте стражнику `Perception`: `sightRange`, `sightAngle` (весь
   конус), `eyeOffset` (высота глаз). Поставьте его `targetKey` в
   `target`, а `lastKnownKey` - в `lastSeen`.
2. Добавьте игроку `Perceivable`: на такие узлы персонажи и смотрят.
3. В **Настройках проекта > AI** добавьте фракции `Guards` и `Player` и
   поставьте им в таблице `Hostile`. Укажите `Guards` в `faction`
   стражника, а `Player` - игрока.
4. Включите **Гизмо > ИИ: конусы зрения, цели, память и шумы**: конус
   стражника, жёлтый луч, пока он замечает, красный - заметил.

## 4. Погоня

Над обходом, первым ребёнком выбора, добавьте `Condition` с `key` =
`target`, `test` = `IsTrue`, а под ним `Sequence`:

- `MoveTo` с `target` = `target` (идёт за игроком, пока тот двигается),
- `Cooldown` 1 секунда, под ним `CallMethod`: `component` - скрипт
  стражника, `method` - его `punch`.

Условие проверяется каждый тик: как только игрок пропал из виду, погоня
сразу останавливается, и выбор идёт дальше.

## 5. Поиск и слух

Между погоней и обходом добавьте ещё две ветки:

- `Condition` `lastSeen` `IsTrue` > `Sequence`: `MoveTo` `lastSeen`,
  `Wait` 3 секунды (оглядывается), `SetValue` `lastSeen` = `0 0 0`.
  Восприятие пишет место, только пока видит игрока, поэтому стёртое
  остаётся стёртым до следующей встречи.
- `Condition` `heard` `IsTrue` > `Sequence`: `LookAt` `heard`, `MoveTo`
  `heard`, `SetValue` `heard` = `0 0 0`; поставьте `heardKey` у
  `Perception` в `heard`.

Шум делает код: шаг, выстрел, брошенный камень.

`StoneThrow.cpp` (в его `onCollision`):

```cpp
ai().noise(node3D().worldPosition(), 12.0f, {node().id()});
```

Его слышно за 12 метров, сквозь стену - вдвое ближе (`wallDamping`).

## 6. Свой лист

Когда `CallMethod` мало, лист - класс игры:

`InReach.cpp`:

```cpp
#include <yqlora/ai/BehaviorLeaves.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>

#include <glm/geometric.hpp>

// Удаётся, когда цель на расстоянии удара.
class InReach : public yqlora::BehaviorLeaf {
public:
    YQLORA_TYPE(InReach, yqlora::BehaviorLeaf)

    std::string target;
    float reach = 1.2f;

    YQLORA_FIELDS(field("target", &InReach::target, PropertyHint::BlackboardKey), field("reach", &InReach::reach))

protected:
    yqlora::BehaviorStatus tick(yqlora::BehaviorContext& context) override
    {
        const auto goal = yqlora::behavior::targetPosition(context, target);
        const auto* self = dynamic_cast<const yqlora::Node3D*>(&context.node);
        if (!goal || !self || glm::length(*goal - self->worldPosition()) > reach) {
            return yqlora::BehaviorStatus::Failure;
        }

        return yqlora::BehaviorStatus::Success;
    }
};

YQLORA_REGISTER_BEHAVIOR_NODE(InReach).description("Удаётся, когда цель на расстоянии удара");
```

После сборки он в меню панели на полке **Листья**, со своими полями.
Узел, чей тип не загружен (модуль не собрался), в панели красный, остаётся
в файле и не удаётся, пока идёт игра.

## 7. Как он думает

В Play выберите стражника: панель подсвечивает выполняющуюся ветку синим,
последний итог каждого узла - зелёным или красным, и показывает его доску
такой, какая она сейчас.

## Что ещё

- **Витрина**: второй боксёрский ринг мастерской с манекеном, который не
  выходит за канаты и бьёт в ответ, и двор ИИ за дверью деревни: стелс
  мимо стражников и манекены, которые идут за морковкой.
- **Из кода**: `blackboard().get/set`, `restart`, `setPaused`,
  `runningNode()` у `BehaviorAgent`, `onTreeFinished`; `visibleTargets()`,
  `canSee`, `lastKnownPosition`, `attitudeTo` у `Perception` и его события
  `onSeen`, `onLost`, `onHeard`.
