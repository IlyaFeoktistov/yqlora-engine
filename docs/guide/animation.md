# Animating a door

[Русская версия](animation.ru.md)

A door that swings open with a creak when the player uses it, and closes
again - made in the Animation panel, without code until the door has to
react to the player. How animation works inside is in the
[animation architecture](../architecture/animation.md).

## 1. A hinge

A door turns around its hinge, not around its middle, so the hinge is its
own node:

1. Add a `Node3D` named `Hinge` where the hinge of the door should be.
2. Put the door mesh (a model, or a blockout box 1 x 2 x 0.1) under it and
   move it 0.5 to the side: now `Hinge` turning around Y swings the door.

## 2. The animation

1. Select `Hinge` and open the **Animation** tab at the bottom (next to
   Files and Log). The panel says the node is not animated: press
   **Animate "Hinge"** and name the animation `Open`. The node gets an
   `AnimationPlayer`, and `Open.yanim` appears next to the scene.
2. The time is at 0. In the inspector, click the diamond left of
   `Transform3D` > `rotation`: a key of the closed door. The diamond fills,
   and a row `Transform3D.rotation` appears in the panel with a key.
3. Set the time to 1 s (drag on the ruler or type it). Press **Rec**
   (it turns red) and turn `Hinge` around Y by 90 degrees with the
   manipulator or in the inspector: the change becomes a key at 1 s.
   Press Rec again to stop recording.
4. Drag the end mark of the ruler to 1 s, or type the length: the
   animation lasts as long as the door opens. `loop` stays `None`.
5. Press play in the panel: the door swings in the scene view. Dragging the
   time shows any moment. This is a preview: when it stops (the square
   button), the door is back where it was, and the scene is not changed by
   it.
6. Ctrl+S saves the scene and the animation file together.

Keys are selected by a click, Ctrl+click or a frame, moved with the mouse
(on steps of 0.1 s; hold Shift for free), deleted with Delete, copied with
Ctrl+C and pasted at the current time with Ctrl+V. Every edit is undone
with Ctrl+Z.

## 3. Smooth motion

A door does not move at one speed: it starts slowly and stops softly.

1. Press the curves button at the right of the panel and click the
   `Transform3D.rotation` row: the three components of the rotation are
   curves (red X, green Y, blue Z).
2. The keys have the tangent `Auto`: the Y curve already eases in and out.
   Right-click a key for `Linear` (constant speed), `Constant` (a jump) or
   `Free`; with `Free` the slopes are typed in the fields under the curves.
3. For a door that swings past and bounces back, double-click the Y curve
   at 0.8 s for a new key and drag it to 100 degrees.

## 4. A creak

1. Add an `AudioSource` to `Hinge` with a creak clip, `playOnStart` off.
2. Right-click the **Events** row of the panel at 0.05 s: **Add event**.
   Click the flag: the component `AudioSource`, the method `play`.
3. In Play the creak sounds when the door starts moving, every time.

## 5. Opening by the player

The player uses things with the ready `Interactor` and `Interactable`
([ready gameplay components](gameplay.md)). A small script decides which
way the door goes:

`Door.hpp`:

```cpp
#pragma once

#include <yqlora/animation/AnimationPlayer.hpp>
#include <yqlora/scripting/Script.hpp>

class Door : public yqlora::Script {
public:
    YQLORA_SCRIPT(Door)

    yqlora::Ref<yqlora::AnimationData> open;  // drop Open.yanim here

    YQLORA_FIELDS(field("open", &Door::open))

    void toggle();

private:
    bool m_open = false;
};
```

`Door.cpp`:

```cpp
#include "Door.hpp"

#include <yqlora/scripting/ModuleScripts.hpp>

YQLORA_REGISTER_SCRIPT(Door).method("toggle", &Door::toggle);

void Door::toggle()
{
    auto* player = node().getComponent<yqlora::AnimationPlayer>();
    if (!player) {
        return;
    }
    m_open = !m_open;
    // Halfway through, the door turns back from where it is.
    const float time = player->isPlaying() ? player->time() : (m_open ? 0.0f : player->length());
    player->speed = m_open ? 1.0f : -1.0f;
    player->play(open);
    player->seek(time);
}
```

1. Add `Door` to `Hinge` and drop `Open.yanim` into its `open` field.
2. Add an `Interactable` with a collider to the door, and in its
   `onInteract` add `Hinge` > `Door.toggle`.
3. In Play, walk to the door and press E: it opens, E again closes it -
   backwards along the same animation, with the same easing.

## 6. A character with bones

A model with a skeleton and animations (glTF from Blender: export with
Skinning and Animation on; the meshes need an Armature modifier, or they
come without bones) is a whole character:

1. Drop the model into the scene: its mesh bends with the bones
   (`MeshSkin`), the bones are ordinary nodes (a sword is a child of the
   hand bone), and its root has an `AnimationPlayer` with every animation
   of the file. The model inspector lists them; set `Jump` to `None` there,
   the others loop.
2. For the player: put the model under the node with a `CharacterController`
   and a `PlayerController`, and add a `CharacterAnimator` to that node.
   Drop the animations into its fields (`idle`, `walk`, `run`, `crouch`,
   `crouchWalk`, `jump`) and set `walkSpeed` and `runSpeed` to the speeds
   the steps were made at: the animator picks the animation by the
   movement, blends it and keeps the feet from sliding.
3. Waving while walking: in `layers` of the model's player add a layer
   `Wave`, its `mask` - the shoulder bone, its `animation` - the wave. Or
   from code: `player.playLayer("Wave", wave, 0.2f)`.
4. A smooth change from code: `player.crossFade(run, 0.3f)`.

The animation yard of the showcase (the portal at the west wall of the
village) has all of it: you are a crash test dummy with bones
(`tools/make_dummy.py` builds it in Blender), with a row of dummies
playing every animation.

## What else

- **Any property animates**: the light's `intensity` for a flickering lamp,
  `active` of a node (a step), a button's position in a menu. Lists and
  records do not.
- **Menus during a pause**: `unscaled` on the player plays by real time,
  when the game's time scale is 0. By default animations follow the scale,
  slow motion included.
- **From code**: `play`, `stop`, `pause`, `resume`, `seek`, `time`,
  `length`, `isPlaying`, `onFinished`; an animation built in code
  (`AnimationData` with tracks and keys) is played after
  `addRuntimeAnimation`.
