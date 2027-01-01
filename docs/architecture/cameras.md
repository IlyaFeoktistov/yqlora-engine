# Cameras

[Русская версия](cameras.ru.md)

Ready camera behavior for a game: free flight, a first-person view, a
third-person camera that avoids walls, following a target, a still shot,
and smooth transitions between them. `Camera3D` (see
[rendering](rendering.md#cameras-and-rendering-done)) only looks; where it
looks is decided by the rigs of this document.

## Decisions [done]

- **A rig is a component for one behavior.** Flight, first person and
  third person have different settings (flight speed, the head's tilt
  limit, distance and wall avoidance), so they are different components
  with a shared base, not one camera with a list of modes where most
  fields do not belong to the chosen mode. A new behavior is a new
  component; it changes neither the base nor the other rigs.
- **A rig moves its own node.** Every frame a rig computes a pose
  (position, rotation, field of view) and puts the node it stands on into
  it. A rig on the node of the `Camera3D` itself therefore just moves the
  camera: a game with one camera needs nothing more.
- **Transitions are a `CameraDirector`.** A component on the node of a
  `Camera3D`: the camera takes the pose of the scene's enabled rig with the
  highest priority, and when the rig changes it flows smoothly from the old
  pose to the new one. Rigs on their own nodes are then shots the camera
  moves between (getting into a car, a cutscene, aiming).
- **Input is actions.** Rigs read input actions by the names in their
  properties (`LookX`, `LookY`, `MoveX`, `MoveY` by default, see
  [input](input.md#default-actions-done)), so the mouse, a stick and key
  rebinding work without code. With `inputEnabled` off only code drives
  the rig.
- **Timing.** Rigs and the director update after the components'
  `onLateUpdate`, when targets have moved for the frame and physics bodies
  are interpolated, so the camera does not lag a frame behind the
  character. Smoothing is given as a time (seconds to half the way), not a
  share per frame, so it does not depend on the frame rate. With
  `unscaledTime` a rig runs during a pause too (the camera of a pause
  menu).

## A rig: the shared part (`CameraRig`) [done]

- `priority` (an integer; higher wins), `blend` (`Default` - the
  director's default transition, `Custom` - this rig's own `blendIn`: a
  curve `Cut`, `Linear`, `EaseInOut` and seconds), `fov` (0 leaves the
  camera's field of view), `unscaledTime`. `inputEnabled` belongs to the
  rigs that read input (CAM.2), not to the base.
- `target` (a node reference) and position and rotation smoothing for the
  rigs that follow something.
- From code: all properties, `pose()` (the pose of the last frame),
  `snap()` - take the pose at once, without smoothing (after the target
  was teleported).

## Kinds of rigs

- **Looking (`LookCamera`)** [done] - the common base of rigs that look
  around: turning by `LookX` and tilting by `LookY` with limits
  (`minPitch`, `maxPitch`), `invertY`, `inputEnabled`. The mouse gives
  movement per frame and turns `sensitivity` degrees per unit; a stick
  gives a deflection and turns at `lookSpeed` degrees per second (see
  [input](input.md#input-actions-done), `actionDelta` and `actionRate`), so
  looking does not depend on the frame rate. `yaw` is around the world
  vertical, plus is to the right; `pitch` - plus is up; the starting ones
  come from the rotation of the rig's node. From code: `yaw()`, `pitch()`,
  `setYawPitch`, `addLook(x, y)` (degrees right and up), `forward()` (where
  it looks over the ground plan: a game moves relative to the camera by
  it).
- **`FlyCamera`** [done] - free flight: `MoveX`, `MoveY` (forward is where
  it looks, with the tilt) and up and down actions along the world axis
  (`Jump` and `Crouch` by default), `speed`, `sprintMultiplier` by
  `Sprint`, `acceleration` and `deceleration` (m/s per second). The rig
  keeps its own place: from code - `teleport(position)` and `velocity()`.
  A spectator, debugging, level editors inside a game.
- **`FirstPersonCamera`** [done] - a first-person view. The rig's node is
  a child of the character's head and stays where it was put relative to
  the parent; `yawNode` is the node that turns horizontally with the
  camera (the character's body, its tilt is lost), otherwise only the rig
  turns. The body is turned by the camera while its input is on or when
  code turns it; otherwise the camera follows the body turned by others
  (a `PlayerController` facing its movement while another camera is
  live), so switching to it starts where the character looks.
- **`ThirdPersonCamera`** [done] - an orbit around a target, looking as
  in `LookCamera` (tilt from -70 to 30 by default): a pivot above the
  target (`pivotOffset`, world axes), `distance` within `minDistance` and
  `maxDistance` with zoom by `zoomAction` (the default action `Zoom`: the
  wheel - `zoomStep` metres per step, the d-pad - `zoomSpeed` m/s),
  `shoulderOffset` to the right, returning behind the target after
  `recenterDelay` seconds without looking (0 never returns) with
  `recenterTime` smoothness. It starts behind the target. **Wall
  avoidance**: a `sphereCast` from the pivot to the camera place with
  `collisionRadius` by `collisionMask`; the query does not see the
  target's own bodies (`QueryFilter::ignore`), even on the same layer as
  the walls. A hit brings the camera closer in the same frame, and it moves
  back out smoothly (`collisionRecovery`) so it does not twitch at the edge
  of a wall. The rig's `positionSmoothing` smooths the pivot, not the
  camera, so a wall brings the camera in even with a lagging pivot. From
  code: `setYawPitch`, `setDistance`, `currentDistance()` (after walls),
  `forward()`.
- **`FollowCamera`** [done] - following with an `offset` (`offsetSpace`:
  the target's or the world's axes), with a lag (position smoothing) and
  `lookAtTarget`: a chase camera, a top-down view, isometric, the side
  view of a platformer. Without `lookAtTarget` it turns as the target (in
  the target's axes) or keeps its node's rotation (in the world's). With a
  `track` (a spline) it rides it like a camera dolly: at the point of the
  track nearest to the offset place.
- **`StaticCamera`** [done] - stands where its node stands; with
  `lookAtTarget` it turns after the target (a security camera, a cutscene
  shot).
- **Shake** (after [noise](noise.md), N.1): `CameraShake` over any rig -
  kicks from code (`shake(strength, seconds)`) and a constant shake by
  noise with a frequency and a falloff.

## The director (`CameraDirector`) [done]

- On the node of a `Camera3D`. Every frame it picks the scene's enabled
  rig with the highest `priority` (on a tie, the one enabled last) and puts
  the camera into its pose, and its field of view if the rig sets one.
- **Transition**: when the rig changes, the camera goes from the pose it
  was in to the new rig's pose over the rig's `blendIn` time (otherwise the
  director's `defaultBlend`) along the curve; the new rig keeps moving
  meanwhile, so the transition lands on a live pose, not a frozen one. A
  change in the middle of a transition starts from the current in-between
  pose.
- Position is interpolated linearly, rotation along the shortest arc
  (slerp), field of view linearly.
- From code: `activeRig()`, `isBlending()`, `cut()` (finish the
  transition at once), the event `onRigChanged` with the old and the new
  rig.
- With no enabled rig the camera stays where it was.
- The director owns its node: rigs on that node take no part in the choice
  and do not move it.
- A field of view set by the game (not by the director) becomes the
  camera's own; a rig with `fov` 0 brings the camera back to it.

## Cursor capture [done]

Looking with the mouse needs a cursor that does not stop at the window's
edge: the `Locked` mode (hidden and still, only its movement comes
through) of an [input context](input.md#input-contexts-done) on the
player, while the scene's `Cursor` service shows the result
(`cursor().mode()`). This is part of input, not of a rig: the game
controls the cursor (a pause menu with its own context gives it back).
In the editor's game view the capture is released when the view loses
focus or Escape is pressed, and comes back with a click on the game
image.

## Editor [done]

- `CameraRig::restPose()` is the pose the rig would take now without
  input, from the nodes as they are, moving nothing: rigs that look around
  - as their node is turned, the third person one - behind the target with
  the walls taken into account, following rigs - from the target. A rig
  gives its own calculation through `poseAtRest`, which is `wantedPose` by
  default.
- A rig has a gizmo: the view frustum from that pose (in Play - from the
  pose of the last frame) and a line to the target.
- The camera preview in the corner of the scene view shows a selected rig
  too: the view from its pose, with the frame settings of its node's camera
  or, if the node is not a camera, of the scene's main camera
  (`editor::cameraPreviewOf`).
- In Play the game view shows the camera with the director, as in the
  game.

## Where the engine ends and the game begins

The engine gives rigs - how a camera flies, looks in first person, avoids
walls, follows and moves from shot to shot - and cursor capture. The game
decides which rig leads when (priorities, enabling and disabling), builds
cutscenes from rigs and transitions, aiming (its own rig with a smaller
`fov` and a higher priority), target lock and everything that belongs to
its rules. Ready player walking built on the rigs is in
[ready-made gameplay components](gameplay.md#walking-with-keys-playercontroller).

## Phases (a commit per phase)

### CAM.1 Rigs and the director [done]

- `CameraRig`, the rig system (updating after `onLateUpdate`),
  `StaticCamera`, `FollowCamera`, `CameraDirector` with priorities and
  transitions.
- Tests: a rig on the camera's node moves the camera; `FollowCamera` keeps
  its offset from a moving target and catches up with smoothing in the
  set time whatever the frame rate; the director takes the rig with the
  higher priority, and disabling a rig returns the previous one; a
  transition lasts `blendIn` and lands on a moving rig; a change in the
  middle of a transition starts from the in-between pose; `Cut` places the
  camera at once; the camera does not lag behind a character moved in
  `onUpdate`.

### CAM.2 First person, flight and the cursor [done]

- `LookCamera`, `FirstPersonCamera`, `FlyCamera`, `Cursor`, `actionRate`
  and `actionDelta`, picking an input action in the inspector.
- Tests: `LookX` turns the `yawNode`, `LookY` tilts the rig and stops at
  the limit; `invertY`; flight by actions with acceleration and braking;
  with `inputEnabled` off input does nothing and `addLook` works; `Locked`
  hides the cursor and gives movement; the game view releases the capture
  on losing focus.

### CAM.3 Third person [done]

- `ThirdPersonCamera` with the orbit, zoom, shoulder, recentering and
  wall avoidance.
- Tests: a wall between the target and the camera brings the camera
  closer in the same frame, and after it the camera moves back smoothly;
  the target's body does not get in the way; distance and tilt limits;
  recentering after `recenterDelay`; `forward()` matches the look
  direction over the plan.

### CAM.4 Editor and documents [done]

- Rig gizmos, the rig preview, icons and descriptions; a "Cameras" guide;
  this file - [done].
- Tests (logic without the interface): a rig's pose in the edited scene is
  computed without input and without moving the node.

### CAM.5 Shake (after N.1)

Done in DS.1 of [explosions and destruction](destruction.md).

- `CameraShake` with kicks and noise shake.
- Tests: a kick fades over its seconds; the same seed gives the same
  shake; shake does not accumulate in the rig's pose.
