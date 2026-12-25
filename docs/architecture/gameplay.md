# Ready-made gameplay components

[Русская версия](gameplay.ru.md)

What almost every game needs, out of the box: add a component and the
character runs, the platform moves, the door opens on a key press, the
player respawns at a checkpoint. Every component is optional and is built
only from the public API of physics, input, cameras and events - the same
one scripts have - so a game it does not suit leaves it out and writes its
own on the same primitives.

Status marks: see [README](README.md).

## Decisions [done]

- **Engine components, not template scripts.** Scripts today are C++ of
  the game module, they need a compiler and a build, while ready things
  must work in a project with no code. An engine component is covered by
  tests, fixes in it reach every project, and it has descriptions,
  translations, icons, gizmos and a guide in the editor. To adjust one for
  yourself, after Luau a **"Make it mine"** item appears in the
  component's menu: a copy of its source lands in the project as a script
  with its own name and takes the component's place on the node with the
  same field values; from then on it is ordinary game code. This works
  because the component is written only against the public API.
- **One component per task.** Walking, moving along a path, health,
  respawning and interaction are separate components that know no more of
  each other than they need. They are tied together by events, including
  [events bound in the inspector](events.md): `Interactable.onInteract` ->
  `PathMover.toggle` is a door without a line of code.
- **Public API only.** A ready component does not reach into engine
  internals: everything it does a script can do by itself. So replacing it
  with your own code loses nothing, and the ready components also serve as
  examples of how to write your own.
- **Input is actions.** Components read actions by the names in their
  properties (the standard ones by default: `MoveX`, `MoveY`, `Jump`,
  `Sprint`, `Crouch`, `Interact`, see
  [input](input.md#default-actions-done)), each has `inputEnabled`, and
  code can drive them without input (a cutscene, AI, a replay).
- **Defaults are a usual third person game**: a 1.8 m tall person walks
  at 4 m/s, runs at 7 m/s, jumps 1.2 m high. Every behaviour can be tuned
  and switched off.
- **A "Gameplay" shelf** in the add component window, with icons and
  descriptions like the others.

## Walking with keys (`PlayerController`) [done]

- On a node with a `CharacterController` (added by itself,
  `requiresComponent`): in `onUpdate` it turns input into a velocity and
  calls `move`, so the camera, which runs after `onLateUpdate`, sees the
  player already moved. The `gameplay` module, the "Gameplay" shelf.
- **Direction**: `moveSpace` - `Camera` (the default: forward is where the
  camera looks, on the ground plane; `camera` is a node reference, empty
  means the main camera of the scene), `World` or `Self` (forward is where
  the node looks, `MoveX` turns it, "tank" controls).
- **Speed**: `walkSpeed`, `sprintSpeed` (`Sprint`; `sprintMode` - `Hold`
  or `Toggle`), `crouchSpeed`; `acceleration` and `deceleration` (m/s per second),
  `airControl` (share of acceleration in the air, 0..1). A stick gives an
  intermediate speed, a keyboard the full one.
- **Jump**: `jumpHeight` in metres (the velocity is computed from the
  height and gravity, so the height stays the same under other gravity),
  `maxJumps` (2 is a double jump), `coyoteTime` (a jump can still be
  pressed a moment after leaving an edge), `jumpBuffer` (a press just
  before the ground fires on landing), `jumpCut` (releasing the button
  cuts the rise: jump height follows press length; 1 switches it off).
  Within a frame it moves at the frame's average vertical speed, so the
  jump height is exact at any frame rate. Walking off an edge without a
  jump and being later than `coyoteTime` loses the ground jump, air jumps
  remain.
- **Gravity**: the physics world gravity times `gravityScale`;
  `maxFallSpeed`. The character controller does not fall by itself (see
  [physics](physics.md#character-controller-done)); this is where it
  falls.
- **Crouching**: `Crouch` (`crouchMode` - `Hold` or `Toggle`),
  `crouchHeight` through `CharacterController::resize` (standing is the
  controller's height on entering the scene); under a low ceiling the character stays
  crouched until there is room.
- **Turning**: `facing` - `ToMovement` (the node turns where it walks
  at `turnSpeed` degrees per second), `ToCamera` (faces where the camera
  looks: third person shooting) or `None` (something else turns it, for
  example `FirstPersonCamera` through `yawNode`).
- **From code**: `setMoveInput(x, y)`, `setSprinting`, `setCrouching` -
  with `inputEnabled` off; `jump()` - always, with the same `jumpBuffer`
  grace; `velocity()` and `setVelocity()` (respawning zeroes the speed,
  knockback and jump pads set their own), `isSprinting()`, `isCrouching()`; events `onJumped`,
  `onLanded` with the fall speed (the game computes fall damage from it)
  and `onCrouchChanged`.
- **Walking by mouse click** is the same component, the `clickToMove`
  way, once there is a navigation map (after the MVP, see
  [navigation](navigation.md#player-control-planned)).

## Moving along a path (`PathMover`, `Rotator`, `Oscillator`) [done]

- **`PathMover`**: the path is the node's position at game start (point
  0), then `points` - a list of scene nodes (they are visible and moved in
  the scene view). The path is taken at game start, so points that are
  children of the node travel with it while the path stays; a door is one
  point. `timing` - `Speed` (`speed`, m/s) or `Duration` (`segmentSeconds`
  per segment), `wait` at each point, `easing` - `Linear` or `EaseInOut`
  (the shared curve `math::ease`), `rotate` (turn to the rotation of the
  point), mode `Once`, `PingPong`, `Loop`, `autostart`.
- **From code and events**: `play()` (by mode), `stop()`, `toggle()` (to
  the other end and stop: a door; midway - turns back on the spot),
  `goTo(index)` (a lift) - through the points in between and without
  stops; `isMoving()`, `currentPoint()`, `pathPoints()` (path points in
  the world: in the game - those taken at start, in the editor - where
  they stand now); events `onArrived(index)` and `onStarted`.
- **A body travels as a body**: the component places the node, and a
  kinematic body on the node follows it (as with `RigidBody::moveTo`), so
  a platform carries a character (`groundVelocity`) and pushes crates.
  Colliders without a body are moved and carry nobody: a platform needs a
  `Kinematic` `RigidBody`.
- **`Rotator`** spins at a constant speed (`speed`, degrees per second)
  around `axis` in node or world axes (`space`).
- **`Oscillator`** sways along a sine: a `positionAmplitude` shift along
  the node's axes and a `rotationAmplitude` tilt around them, `period`,
  `phase`. It is an addition to the node's pose: every frame it takes off
  the previous shift and puts on the new one, so it combines with
  `Rotator`, `PathMover` and a moving parent. `swingEnds()` gives the
  extreme positions for the gizmo.
- **Gizmos** of the selected node: the path as a line through numbered
  points, the sway as a segment (theme colour `motionGizmo`).

## Health, damage and respawning [done]

- **`Health`**: `maxHealth`, `health`, `invulnerableTime` (after a hit),
  regeneration (`regenPerSecond` after `regenDelay` without damage).
  `damage(amount, source)`, `heal(amount)`, `kill()`, `revive()`,
  `isDead()`; events `onDamaged(amount, source)`, `onHealed`, `onDied`,
  `onRevived`. `destroyOnDeath` (off) destroys the node after `onDied`.
  Defaults: 100 health, 0.5 s of invulnerability, no regeneration (3 s
  delay once it is on). `damage` returns whether the damage got through;
  `setHealth` sets the starting health without events.
- **`DamageZone`** (on a trigger collider): damage to those with a
  `Health` - `damageOnEnter` and `damagePerSecond`, a layer mask. Spikes,
  lava, fire. The damage per second piles up with time and is delivered as
  soon as `Health` accepts it, so over the time inside the zone takes
  `damagePerSecond` a second at any frame rate and any invulnerability; a
  dead one piles nothing up.
- **Zones and triggers**: `DamageZone`, `KillZone` and `Checkpoint` listen
  to every trigger collider of their node through `TriggerWatch` (open
  API, a game zone of its own uses it too); a node that entered through
  several triggers enters once. A collider is not a required component
  (it is abstract, there is nothing to add by itself): a zone on a node
  without a trigger writes a warning to the log.
- **`KillZone`** (on a trigger): `kill()` on whoever enters; one without a
  `Health` but with a `Respawner` respawns at once. The pit under a level.
- **`Respawner`** on the player: after death (it sees `Health` become dead,
  so the order the components were added in does not matter) or on
  `respawn()`, and `delay` seconds (1 by default), it moves the node
  (`teleport` of a body, the node of a character) to the last respawn
  point, zeroes the velocity (of the body, and `PlayerController::setVelocity`),
  calls `revive()`; event `onRespawned`; `setCheckpoint`, `checkpoint()`,
  `isWaiting()` from code. The first point is `spawnPoint` (a node reference), empty
  means where the node stood at game start.
- **`Checkpoint`** (on a trigger): a node with a `Respawner` entering it
  makes this node (its position and rotation) its respawn point; `once`
  fires only once; event `onReached(node)`, `isReached()`. Points are not kept between runs: saving the game is the
  game's business (see [build](build.md)).

## Interaction (`Interactor`, `Interactable`) [done]

- **`Interactable`** on an item with a collider: `prompt` (hint text, a
  translation key such as "Open"), `enabled`, `holdTime` (0 is a press,
  otherwise a hold: a chest, a lever); events `onInteract(interactor)`,
  `onFocused`, `onUnfocused` (highlighting), `onHoldProgress`.
- **`Interactor`** on the player picks one item: `mode` - `Look` (what a
  ray from the camera to the screen centre hits, within `distance` of the
  node, not of the camera, so it works in third person too; triggers
  without an `Interactable` let the ray through, walls block it),
  `Nearby` (the nearest in a cone in front of the node) or `Ahead` (the
  nearest to the middle of a sphere of diameter `distance` that touches
  the node and lies in front of it along the camera's view on the ground
  plane: third person, where the player runs one way and the camera shows
  where they will reach), `distance`, a
  layer mask, the `Interact` action. From code: `current()`,
  `interact()`; event `onFocusChanged`. Defaults: `Nearby`, 2.5 m, a cone
  of 60 degrees each way.
- **Picking**: an item is an enabled `Interactable` on the node of the
  collider found or above it (a door whose collider is a child). All
  modes see triggers (a large interaction zone around a small item) and
  never the player's own bodies. `Look` takes the first hit of the ray, so
  a wall blocks; `Nearby` takes the item nearest to the node by the
  position of its node among the colliders within `distance`, whose
  direction is inside the cone, walls do not block; `Ahead` the same, but
  by the distance to the middle of the sphere among the colliders touching
  it. The camera's tilt does not count in `Ahead`: a third-person camera
  looks down, and the sphere would sink into the floor.
- **Input**: an item with `holdTime` 0 works on the press of the action;
  otherwise the hold piles up, `onHoldProgress` reports its share, a
  release or a change of the picked item resets it, and after it worked
  it does not work again until released. `interact()` from code works at
  once, without a hold and with the input off. `Interactable::setFocused`
  and `setHoldProgress` are open: an interactor of the game's own drives
  the same item.
- **The on-screen hint** is a ready player UI element `InteractionPrompt`
  ("[E] Open" with the key of the current action binding and a hold
  circle): it takes an `Interactor` by reference, empty means the first in
  the scene; with a gamepad connected it shows the gamepad button
  ([player interface](ui.md)) **[done]**.

## Pickups (`Pickup`) [done]

- **`Pickup`** on an item with a trigger: a coin, an egg, ammo, a crop. A
  node of the group `pickerGroup` ("player" by default, empty means any
  node) that enters a trigger of its node picks it up: event
  `onPicked(picker, item, amount)`, then the item node leaves the scene
  (`destroyOnPick`); `isPicked()` from code. It listens through
  `TriggerWatch`, like the zones, and is picked once.
- **What a pickup gives** (score, health, a place in the backpack) is the
  game's business through the event: one backpack method serves every
  item, they differ by `item` and `amount`.

## Editor

- `PathMover` draws the path as a line through the points with point
  numbers; `Oscillator` its range; `Interactor` its search ray, cone or sphere
  (`InteractionGizmo`, the theme colour `interactionGizmo`); zones are
  visible as their colliders.
- In Play the inspector shows the current health of a `Health` and the
  path segment of a `PathMover`.

## Where the engine ends and the game begins

The engine gives primitives (character controller, bodies, triggers,
rigs, input) and on top of them the ready components of this document:
walking, moving along a path, health with damage zones and respawning,
interaction with a hint. The game decides its rules: what counts as
damage and from what (weapons, teams, armour, damage types), what happens
on death (animation, a game over screen, losing lives), what an item does
on interaction, how progress is saved. If a ready component does not fit
(other controls, another health model), the game leaves it out:
everything it does is done with the same API from a script.

## Phases (a commit per phase)

### GM.1 Walking with keys [done]

- `PlayerController`, the "Gameplay" shelf, icons and descriptions.
- Tests: `MoveY` with `Camera` leads forward along the camera view on the
  ground plane, even when the camera looks down; acceleration and
  deceleration follow their `acceleration` and `deceleration`; a jump
  rises `jumpHeight` under different gravity; a jump `coyoteTime` after an
  edge works, later it does not; a press `jumpBuffer` before the ground
  jumps on landing; `maxJumps` 2 is a double jump, a third is not;
  `jumpCut` - a short press is lower; under a ceiling crouching is not
  released; `ToMovement` turns at `turnSpeed`; with `inputEnabled` off
  input does nothing and `setMoveInput` works; `onLanded` carries the fall
  speed.

### GM.2 Moving along a path [done]

- `PathMover`, `Rotator`, `Oscillator`, their gizmos.
- Tests: `PingPong`, `Loop` and `Once` pass the points in their order
  with `wait`; `toggle` midway turns back to the other end; `onArrived`
  once per point; a kinematic platform carries a character standing on
  it; the path is taken from game start, not from moved points;
  `Oscillator` is back at the start after a period and combines with
  `Rotator`.

### GM.3 Health, damage and respawning [done]

- `Health`, `DamageZone`, `KillZone`, `Respawner`, `Checkpoint`.
- Tests: damage within `invulnerableTime` does not pass; regeneration
  only after `regenDelay`; health stays within 0 and `maxHealth`;
  `onDied` fires once; `DamageZone` per second damages by time, not by
  frames; `KillZone` respawns even without a `Health`; `Respawner` moves
  to the last reached `Checkpoint` and kills the velocity; `once` fires
  once.

### GM.4 Interaction and the guide [done]

- `Interactor`, `Interactable`, their gizmos; the "Ready-made gameplay
  components" guide (a character, a door, a lift, lava, checkpoints
  without code).
- Tests: `Look` picks the item under the screen centre, a wall between
  them blocks it; `Nearby` picks the nearest in the cone and not one
  behind; `Ahead` picks in the sphere along the camera, not the player's
  turn, and the camera's tilt does not matter; `holdTime` - the event only after the hold, releasing resets;
  a disabled `Interactable` is not picked; `onFocused` and `onUnfocused`
  once per change.

### GM.5 On-screen hint (step 8, after UI.5) [done]

- `InteractionPrompt` in the player UI.
- Tests: the hint shows the key of the current binding, the new one after
  rebinding; hidden without an item; the hold circle follows `holdTime`.

### GM.6 "Make it mine" (after Luau)

- A component menu item: a copy of a ready component's source as a Luau
  script in the project, replacing the component on the node and carrying
  the field values over; this file - [done].
- Tests: after the replacement the field values are the same; the copy
  behaves like the component on the same GM.1 tests; references of other
  components to the replaced one lead to the script.
