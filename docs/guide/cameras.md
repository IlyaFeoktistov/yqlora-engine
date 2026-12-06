# Cameras

[Русская версия](cameras.ru.md)

A camera that follows the player and does not look through walls, a first
person view, free flight and transitions between shots - without code of
your own. `Camera3D` only looks; where it looks is decided by rigs -
components with one behaviour each. How it works inside is in the
[cameras architecture](../architecture/cameras.md).

## 1. A camera behind the player

1. The scene has a player - a node with a `PlayerController` (it adds a
   `CharacterController` by itself): the player walks with keys relative
   to the camera.
2. Select the scene's camera and add a `ThirdPersonCamera` to it (the
   "Cameras" shelf).
3. Drag the player node into the `target` field.
4. Add an `InputContext` to the player (the "Gameplay" shelf): it locks
   the cursor, so the mouse turns the camera without stopping at the
   window's edge.
5. Press Play and click the game view: the mouse moves the camera around
   the player, the wheel zooms, a wall between the player and the camera
   moves the camera in toward the player.

What to tune: `pivotOffset` - the point above the target the camera looks
at (a person's head is 1.6 m); `distance` and its limits;
`shoulderOffset` - an over-the-shoulder view; `recenterDelay` - after how
many seconds without the mouse the camera goes behind by itself;
`collisionRadius` - how close the camera comes to walls. The player's own
bodies never get in the camera's way.

The scene view draws a pyramid where the rig will stand at game start and
a line to the target; the preview in the corner shows the view from
there.

## 2. A first person view

1. Give the player a child "Head" at eye height and a `Camera3D` under it.
2. Add a `FirstPersonCamera` to the camera and drag the player node into
   `yawNode`: the body turns left and right with the camera, and only the
   camera tilts.
3. The tilt limits are `minPitch` and `maxPitch`; mouse sensitivity is
   `sensitivity`, stick speed is `lookSpeed`, `invertY` inverts.
4. Add an `InputContext` to the player: the cursor is hidden and still,
   the mouse only turns.

For the player to walk with keys without code of your own, add a
`PlayerController` to it with `facing` - `None`: forward is where the
camera looks. Your own walking is built on the rig's `forward()` - the
view direction over the ground:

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

## 3. Free flight

`FlyCamera` flies with the movement keys (WASD), up with `Jump` (Space),
down with `Crouch` (Ctrl), faster with `Sprint` (Shift); it looks like the
first person one. `speed`, `acceleration` and `deceleration` set how it
starts and stops. It suits a spectator, debugging and an in-game level
editor; `teleport(position)` moves it from code.

## 4. Several shots and transitions

1. Add a `CameraDirector` to the scene's camera.
2. Put the rigs on their own nodes, not on the camera: a
   `ThirdPersonCamera` with `priority` 0, a `StaticCamera` by the door with
   `priority` 10, disabled.
3. The camera stands in the pose of the enabled rig with the highest
   `priority` and moves over smoothly when the leading rig changes: the
   director's `defaultBlend` or the rig's own `blendIn` (`blend` -
   `Custom`).
4. Enable the shot by the door (from code or with a trigger event in the
   inspector) - the camera flows to it; disable it - it returns to the
   player.

More rigs: `FollowCamera` follows with an offset (a chase camera, a top
down view, a side view), `StaticCamera` stands still and may track a
target. The director's `onRigChanged` reports a change of shot, `cut()`
ends a transition at once.

## 5. The cursor

The cursor is set by input contexts (`InputContext`), not by code. The
`cursor` of the top context: `Locked` - the cursor is hidden and still,
only the mouse movement comes through (looking with the mouse); `Hidden` -
hidden, but moving; `Visible` - the usual one (menus).

- On the player: an `InputContext` as it is added - `Locked`, the groups
  `Gameplay` and `Camera` (Project Settings > Input gives every action a
  group).
- A pause menu: its own `InputContext` with `priority` 1, `cursor`
  `Visible`, its own group (for example `UI`) and `blockLower` on, kept
  disabled. Enable it when the menu opens: the cursor shows, the player and
  the camera stop; disable it - everything comes back. A `Jump` held
  through closing the menu does not jump until pressed again.
- A camera that turns only while the right button is held: `cursorHoldAction`
  - `Aim`.
- `cursor().mode()` tells what the stack asks for, `input().isActionMuted(name)`
  - whether an action is muted now.

In the editor the game view gives the cursor to the game while it is focused:
Escape gives the cursor back to the editor, a click on the game image
gives it to the game again.

## 6. Good to know

- With `inputEnabled` off a rig does not listen to the mouse and keys,
  only code drives it: `setYawPitch`, `addLook` (weapon recoil),
  `setDistance`.
- `unscaledTime` - the rig moves during pause too (a pause menu camera).
- Look and move actions are names from Project Settings > Input (`LookX`,
  `LookY`, `MoveX`, `MoveY`, `Zoom`...); the rig's inspector picks them
  from a list, rebinding keys does not touch code.
- The mouse turns `sensitivity` degrees per unit of movement, a stick at
  `lookSpeed` degrees per second: the look speed does not depend on the
  frame rate.
- Your own ray "from yourself" (a character's sight, aiming) can skip your
  own body too: `QueryFilter{.ignore = ...}` in physics queries.
