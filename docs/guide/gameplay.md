# Ready gameplay components

[Русская версия](gameplay.ru.md)

A character that runs and jumps, a door that opens on a press, a lift,
lava and checkpoints - without a line of code of your own. These are
components on the "Gameplay" shelf, each with one job; they are linked by
events in the inspector. How it works inside is in the
[ready gameplay components architecture](../architecture/gameplay.md).

## 1. A character

1. Create a "Player" node (`Node3D`) and add a `PlayerController` to it:
   it adds a `CharacterController` by itself. Put a model or a capsule
   under the player for looks.
2. Add an `InputContext` to the player: the cursor is locked, walking and
   looking work.
3. Add a `ThirdPersonCamera` to the scene's camera and drag the player
   into `target` (see [cameras](cameras.md)).
4. Play: WASD walks relative to the camera, Shift runs, Ctrl crouches,
   Space jumps.

Speeds, jump height, the double jump and turning to the movement are
fields of `PlayerController`; the hint on hovering a field tells what it
does.

## 2. A door on a press

1. A "Door" node with a model and a `BoxCollider`; add a `RigidBody` with
   `motion` - `Kinematic` to it, so the door pushes whoever is in the way.
2. Make a child "Open" where the door stands open and add a `PathMover`
   to the door: the "Open" node in `points`, `mode` - `Once`, `autostart`
   off.
3. Add an `Interactable` to the door, `prompt` - "Open".
4. Add an `Interactor` to the player: `mode` - `Look` to use what the
   camera looks at (first or third person, with a crosshair), `Nearby` to
   use the nearest item in front of the player, `Ahead` to use the item in
   front of the player in the direction the camera looks (third person
   without a crosshair).
5. In the door's `onInteract` press "Add", drop the door node onto the
   field and choose `PathMover` and the method `toggle`.

Play: walk up to the door and press E - the door opens, again - it closes.
A chest opened by holding E is the same with a `holdTime` on the
`Interactable`; `onHoldProgress` tells how much is left.

## 3. A lift

1. A platform with a `BoxCollider`, a `RigidBody` (`Kinematic`) and a
   `PathMover`.
2. Child points at the height of each floor, in `points` in order,
   `mode` - `PingPong`, `wait` - how long to stand at a floor.

A player standing on the platform rides with it. A lift on a button:
`autostart` off, and a button with an `Interactable` calls the lift's
`goTo` or `toggle` in `onInteract`.

## 4. Health, lava and a pit

1. Add a `Health` (100 health) and a `Respawner` to the player.
2. Lava: a node with a `BoxCollider`, turn `isTrigger` on, add a
   `DamageZone`: `damageOnEnter` - a hit on entering, `damagePerSecond` -
   damage while standing in it.
3. A pit: a wide trigger under the level with a `KillZone`.

Play: in the lava health melts away, at zero the player appears after
`delay` seconds where they started, with full health. One who falls into
the pit - the same at once. A zone without a trigger collider sees nothing
and says so in the log.

`onDamaged`, `onDied` and `onRevived` of `Health` are for your own health
display, sound and animation; `invulnerableTime` is how many seconds
after a hit damage does not get through, `regenPerSecond` is
regeneration.

## 5. Checkpoints

1. A trigger on the way with a `Checkpoint`; turn the node to where the
   player should look after respawning.
2. A player with a `Respawner` who reaches the point now respawns here.
   `once` - the point works only the first time; `onReached` - for a flag
   or a sound.

Points are not kept between runs: saving the game is up to the game.

## 6. Coins

1. A coin: a node with a mesh and a `SphereCollider`, turn `isTrigger`
   on, add a `Pickup`: `item` - "coin", `amount` - 1. Add the player to
   the group "player" (the node's groups in the inspector).
2. In `onPicked` of the coin press "Add" and choose the method of your
   score or backpack: it gets who picked it up, `item` and `amount`.

Play: the player walks through the coin, the method is called and the
coin disappears. `destroyOnPick` off - the coin stays (a well with water),
but still works only once.

## 7. From code

Everything in the inspector is in code too: `damage`, `heal`, `kill`,
`revive` of `Health`, `respawn` and `setCheckpoint` of `Respawner`,
`interact` of `Interactor` and `Interactable`, `setVelocity` of
`PlayerController` (knockback, a jump pad). If a ready component does not
fit, write your own script on the same primitives: the ready components
are made of the open API only.
