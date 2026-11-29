# Камеры

[English version](cameras.md)

Камера, которая ходит за игроком и не заглядывает сквозь стены, вид от
первого лица, свободный полёт и переходы между ракурсами - без своего
кода. `Camera3D` только смотрит; куда она смотрит, решают риги - компоненты
с одним поведением каждый. Как это устроено внутри - в
[архитектуре камер](../architecture/cameras.ru.md).

## 1. Камера за игроком

1. В сцене есть игрок - узел с `PlayerController` (он сам добавит
   `CharacterController`): игрок ходит клавишами относительно камеры.
2. Выберите камеру сцены и добавьте ей `ThirdPersonCamera` (полка
   "Камеры").
3. В поле `target` перетащите узел игрока.
4. Нажмите Play и щёлкните по окну игры: мышь водит камеру вокруг игрока,
   колесо приближает, стена между игроком и камерой придвигает камеру
   к игроку.

Что настроить: `pivotOffset` - точка над целью, на которую смотрит камера
(голова человека - 1.6 м); `distance` и её пределы; `shoulderOffset` -
вид через плечо; `recenterDelay` - через сколько секунд без мыши камера
сама уходит за спину; `collisionRadius` - как близко камера подходит к
стенам. Тела самого игрока камере не мешают никогда.

Окно сцены рисует пирамиду там, где риг встанет в начале игры, и линию к
цели; превью в углу показывает вид оттуда.

## 2. Вид от первого лица

1. У игрока сделайте ребёнка "Голова" на высоте глаз и под ним
   `Camera3D`.
2. Камере добавьте `FirstPersonCamera`, в `yawNode` перетащите узел
   игрока: тело поворачивается вместе с камерой влево и вправо, а
   наклоняется только камера.
3. Пределы наклона - `minPitch` и `maxPitch`; чувствительность мыши -
   `sensitivity`, скорость стика - `lookSpeed`, `invertY` - инверсия.

Чтобы игрок ходил клавишами без своего кода, добавьте ему
`PlayerController` с `facing` - `None`: вперёд - туда, куда смотрит
камера. Свою ходьбу строят на `forward()` рига - направлении взгляда по
земле:

```cpp
#include <yqlora/camera/FirstPersonCamera.hpp>
#include <yqlora/physics/CharacterController.hpp>
#include <yqlora/scripting/Script.hpp>

class Walker : public yqlora::Script {
public:
    YQLORA_SCRIPT(Walker)

    float speed = 4.0f;
    yqlora::ComponentRef<yqlora::FirstPersonCamera> view;

    YQLORA_FIELDS(field("speed", &Walker::speed).range(0.0f, 20.0f), field("view", &Walker::view))

    void onStart() override
    {
        // Курсор спрятан и стоит на месте, мышь только поворачивает.
        cursor().setMode(yqlora::CursorMode::Locked);
    }

    void onUpdate(float delta) override
    {
        auto* rig = scene().find(view);
        auto* controller = node().getComponent<yqlora::CharacterController>();
        if (!rig || !controller) {
            return;
        }
        const yqlora::Vec3 forward = rig->forward();
        const yqlora::Vec3 right(-forward.z, 0.0f, forward.x);
        const yqlora::Vec3 move = forward * input().actionValue("MoveY") + right * input().actionValue("MoveX");
        controller->move(move * speed, delta);
    }
};
```

## 3. Свободный полёт

`FlyCamera` летает клавишами движения (WASD), вверх по `Jump` (пробел),
вниз по `Crouch` (Ctrl), быстрее с `Sprint` (Shift); смотрит, как первое
лицо. `speed`, `acceleration` и `deceleration` задают, как она трогается и
останавливается. Годится для наблюдателя, отладки и редактора уровня
внутри игры; `teleport(position)` переносит её из кода.

## 4. Несколько ракурсов и переходы

1. Добавьте камере сцены `CameraDirector`.
2. Риги поставьте на свои узлы, а не на камеру: `ThirdPersonCamera` с
   `priority` 0, `StaticCamera` у двери с `priority` 10 и выключенный.
3. Камера стоит в позе включённого рига с наибольшим `priority` и плавно
   переходит, когда главный риг сменился: `defaultBlend` у режиссёра или
   свой `blendIn` у рига (`blend` - `Custom`).
4. Включите ракурс у двери (из кода или событием триггера в инспекторе) -
   камера перетечёт к нему, выключите - вернётся к игроку.

Ещё риги: `FollowCamera` - следует со сдвигом (камера погони, вид сверху,
боковой вид), `StaticCamera` - стоит на месте и, если нужно, следит за
целью. `onRigChanged` режиссёра сообщает о смене ракурса, `cut()`
заканчивает переход сразу.

## 5. Курсор

`cursor().setMode(...)` скрипта: `Locked` - курсор спрятан и стоит на
месте, приходит только движение мыши (обзор мышью); `Hidden` - спрятан, но
двигается; `Visible` - обычный (меню). В редакторе окно игры отдаёт курсор
игре, пока оно в фокусе: Escape возвращает курсор редактору, щелчок по
картинке игры - снова игре.

## 6. Что полезно знать

- `inputEnabled` выключен - риг не слушает мышь и клавиши, его ведёт
  только код: `setYawPitch`, `addLook` (отдача оружия), `setDistance`.
- `unscaledTime` - риг двигается и на паузе (камера меню паузы).
- Действия обзора и движения - имена из Настройки проекта > Input
  (`LookX`, `LookY`, `MoveX`, `MoveY`, `Zoom`...); в инспекторе рига их
  выбирают из списка, переназначение клавиш код не трогает.
- Мышь поворачивает на `sensitivity` градусов за единицу сдвига, стик - со
  скоростью `lookSpeed` градусов в секунду: скорость обзора не зависит от
  частоты кадров.
- Свой луч "от себя" (взгляд персонажа, прицел) тоже не видит своего
  тела: `QueryFilter{.ignore = ...}` в запросах физики.
