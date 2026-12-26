# Animation

[Русская версия](animation.ru.md)

Animating properties of nodes and components over time: the animation
resource, the component that plays it and the editor panel with keys on a
time line.

Status marks: see [README](README.md).

## Decisions [done]

- **Any registered property can be animated.** A track names a node and a
  property of the node or of one of its components; what can be animated
  comes only from the type registry, so a property added to a type (also a
  script field) can be animated with no extra work.
- **Three parts, each on its own**: the animation resource `.yanim` (tracks
  and keys, no scene), the `AnimationPlayer` component (which animation,
  time, speed), the Animation panel of the editor (editing). The resource
  knows nothing about the player, the player knows nothing about the panel.
- **Paths, not IDs**, inside an animation: a track names its node by the
  path from the root node of the player (`Body/Arm`), so one animation fits
  every copy of a model or a scene with the same tree.
- **Values are interpolated by their type**, never by a guess: numbers and
  vectors by the same curve as `Curve` (`math/Curve.hpp`: tangents `Auto`,
  `Linear`, `Constant`, `Free` with slopes), each component on its own;
  colours in linear RGB; bool, int, enum, string, node and resource
  references only step.
- **Angles are interpolated as numbers**: `Transform3D.rotation` is Euler
  degrees, so keys 0 and 720 spin a wheel twice. The short way is chosen
  when a key is made, not when it plays: the editor writes a new rotation
  key with each angle shifted by whole turns to the closest of the
  neighbouring key (`setKey`; the manipulator already keeps the angles
  continuous with `math::closestEulerDegrees`), so 350 then 10 is stored as 350 then 370
  and passes through 0. Bones of skeletons (SK.1) have their own rotation
  tracks of quaternions.
- **Animation runs in the update phase**, as the scene system
  `AnimationSystem` in `systems.update`, after `onUpdate` of scripts:
  scripts start, stop and seek animations in `onUpdate` and see the
  animated values in `onLateUpdate`. Physics in the fixed step sees the
  values of the previous frame.
- **Edits of an animation are in the edit history** (undo and redo) and are
  saved with Ctrl+S together with the scene; an unsaved animation is marked
  like an unsaved scene. Keys are edited often and many at once, so undo
  is needed from the start.
- **The format grows by additions**: skeletons, skinning, animations from
  glTF and blending of poses came without changing the format of `.yanim`;
  a state machine and values inside a material come the same way (see
  "Later").

## Animation resource [done]

A `.yanim` file (JSON, `FileFormat` version 1):

```json
{
    "length": 2.0,
    "loop": "Loop",
    "tracks": [
        {
            "node": "Body/Arm",
            "component": "Transform3D",
            "property": "rotation",
            "type": "Vector3",
            "keys": [
                {"time": 0.0, "value": [0, 0, 0], "tangent": "Linear"},
                {"time": 1.0, "value": [0, 90, 0], "tangent": "Free",
                 "inSlope": [0, 0, 0], "outSlope": [0, 45, 0]},
                {"time": 2.0, "value": [0, 0, 0]}
            ]
        },
        {
            "node": "Body",
            "component": "MeshRenderer",
            "property": "visible",
            "type": "Bool",
            "keys": [{"time": 1.5, "value": false}]
        }
    ],
    "events": [{"time": 1.0, "node": "", "component": "Footsteps", "method": "step"}],
    "version": 1
}
```

- `length` in seconds; `loop`: `None` (stops at the end and keeps the last
  values), `Loop`, `PingPong`.
- A track: `node` (a path from the root of the player, empty for the root
  itself), `component` (the type name, empty for a property of the node;
  the first component of that type, `#n` for another one: `Light3D#1`),
  `property` (its registered name), `type` (the `PropertyType` of the
  property: the cache of resources has no type registry, since components
  of scripts register later, so the keys are read by this type), `keys`
  sorted by time. Lists, records and component references are not
  animated: they have no single value that changes over time.
- Key values of enums are value names (the order in code may change), key
  values of node references are paths from the root of the player (so the
  animation fits every copy of the tree); both become values of the
  property when the animation starts.
- A key: `time`, `value` (the same JSON as the property in a scene file),
  `tangent` as in `CurveKey` (`Auto` by default), and for `Free` the slopes
  `inSlope` and `outSlope` of the value's type (one per component of a
  vector or colour). Values that only step ignore the tangent. The segment
  between two keys is the Hermite spline of `Curve`, one code for both.
- Events call a registered method without arguments on a component at a
  time; an event is called once per pass over its time, also when a frame
  jumps over it.
- A property renamed with `formerly` is found by its old name, and the new
  one is written, as in scene files. A track whose node, component or
  property is not found is skipped with one message in the log and kept in
  the file unchanged.
- A track whose keys are not of its type, or whose type is not animated,
  is an error of the track: it is skipped with a message in the log and
  kept in the file as it was. The type of a track is checked against the
  property when the animation starts; another type is not converted.

## Playing [done]

```cpp
auto& player = node().component<AnimationPlayer>();
player.play(walk);              // a resource reference
player.speed = 1.5f;
player.seek(0.5f);
if (!player.isPlaying()) { ... }
player.stop();                  // to the start, values stay as they are
player.crossFade(run, 0.3f);    // run takes over in 0.3 s
player.playLayer("Wave", wave, 0.2f);  // on the layer "Wave", over the base
```

- `AnimationPlayer` properties: `animations` (a list of `.yanim`
  references), `autoplay` (one of them, started in `onStart`), `speed`
  (negative plays backwards), `root` (a node reference, the owner when
  empty), `unscaled` (plays by real time: menus animate while the game is
  paused by the time scale of `GameTime`; by default animations follow the
  scale, slow motion included). Methods are registered, so scripts in
  every language and the visual palette get them.
- `onFinished` is an event of the player for scripts (`None` loop only).
- While no animation plays, the player writes nothing: properties keep the
  values set by scripts or the scene.
- Resolving paths to nodes and properties is done when an animation starts
  (`AnimationBinding`, which keeps IDs, not pointers), and again when the
  tree changes (`AnimationSystem::onBranchChanged`: a node moved, turned
  on or off) or a target left the scene, not every frame. A track without
  a target is skipped with one message per start of the animation.
- Events: a frame going forward calls the events in `[from, to)`, so an
  event exactly at the start is called and none twice; a one-shot (`None`)
  also calls the event exactly at its end. A loop calls them on every
  pass, up to 16 passes per frame (a frame of a minute over an animation
  of a hundredth of a second would call them thousands of times; the time
  stays right). `seek` jumps without events.
- A reload of the resource (a new revision) resolves the tracks again and
  keeps the time.

## From code [done]

Everything the inspector and the panel do is in the API: `AnimationPlayer`
methods `play`, `crossFade`, `stop`, `pause`, `resume`, `seek`, `playLayer`,
`stopLayer`, `setLayerWeight`, `time`, `length`, `lengthOf` (the length of any animation: a script takes a layer with a one-off move such as a punch off after it), `isPlaying`, `isPaused`,
`current`, its fields, and the `onFinished`
event; an animation made in code (`AnimationData` with tracks and keys,
`addRuntimeAnimation`, changed with `updateRuntimeAnimation`) plays like
one from a file,
so a game can build a short animation on the fly (a door opening by the
angle the player pushed it). A test of every phase checks the effect, not
only the call.

## Ready components [done]

- **`CharacterAnimator`** on the node of a character with a
  `CharacterController`: picks `idle`, `walk`, `run`, `crouch`,
  `crouchWalk` or `jump` by the speed, the ground and the crouch and
  sprint of a `PlayerController` (in the air is its `isAirborne`: jumped,
  or off an edge for its `coyoteTime`; without it, longer than
  `kGroundGrace` without the ground), blends with `fade`, and plays walking at
  the speed it was made at (`walkSpeed`, `runSpeed`, `crouchSpeed`), so the
  feet do not slide. It plays on `player` or on the first
  `AnimationPlayer` of its branch (the model under the player node); a
  missing animation falls back to the nearest one.
- A layer of a player can play its `animation` from the start of the game,
  with no script: a character that walks and waves is a base and a layer.

## Where the engine ends and the game begins

The engine stores animations, interpolates any registered property, plays
them on a player and calls events at their times; the editor makes them.
The game decides what plays when: a door script starts `open`, an enemy
script switches `walk` and `attack`. Blending, layers and state machines
of characters come with skeletons (SK.2) as engine primitives; which
states a character has is the game's.

## Editor: the Animation panel [done]

A panel at the bottom, a tab next to Files and Log.

```
Hero [walk v] [|<] [>] [>|] [x]  0.50 s / 2.00 s  [Loop v] [snap 0.10 s] [Rec] [Curves]
-----------------------------------------------------------------------------
                                | 0        0.5      1        1.5      2
 Body/Arm  Transform3D.rotation |  <>                <>                <>
 Body  MeshRenderer.visible     |                            <>
 Events                         |                  |>
```

- The panel edits the animations of the `AnimationPlayer` selected in the
  tree (or of the player above the selected node); the second list chooses
  the animation, "New animation" creates a `.yanim` through the creation
  window. Any other selected node gets the button "Animate": it adds an
  `AnimationPlayer` to the node and creates its first animation, so any
  object of the scene is keyed and saved as an animation with Ctrl+S.
- **Time line**: a ruler with zoom (wheel) and scroll, the current time as
  a line dragged with the mouse, snapping of time to steps (0.1 s by
  default, off with Shift), the length dragged at the end of the ruler.
- **Keys**: diamonds on the rows of tracks; select by click, Ctrl+click and
  a frame; drag in time; Delete; Ctrl+C and Ctrl+V at the current time;
  the tangent of the selected keys and deleting them in the context menu;
  deleting a track in the menu of its name. Events are flags on their own
  row: added by its context menu at the clicked time, dragged in time, a
  click opens the node, component and method (the methods without
  arguments of that component type to choose from).
- **Scroll**: the wheel zooms the time to the cursor (`TimelineView`),
  Shift+wheel and the middle button scroll it; the divisions are 1, 2 or
  5 times a power of ten, never closer than 60 pixels.
- **Adding keys**: a key diamond to the left of every animatable property
  in the inspector, and "Add a key at the current time" in the menu of
  the row (a filled diamond: a key at this time, an outline: the property
  has a track; `PropertyKeys` beside `PropertyOverrides`); the record mode (Rec): every change of a property in
  the inspector or by a manipulator adds or changes a key of its track,
  creating the track when there is none.
- **Preview**: dragging the time or pressing play applies the animation to
  the edited scene. The values the animation changes are kept before the
  first preview and written back when the preview stops, the panel is
  hidden or closed, the scene is saved or compared for "unsaved", Play
  starts or the game module reloads, so a preview never makes the scene
  changed and never gets into the file or into the game.
- **Curves** of a track (the value over time) are a second view of the
  panel, switched by a button: the name of a float or vector track on the
  left shows a curve per component (the colours of the axes) on the same
  time scale. A key is dragged in time and value, a double click adds a
  key on the nearest curve with the other components taken from their
  curves, a right click sets the tangent; a key is one for all components,
  so moving it in time moves it on every curve. The fields under the view
  give the exact time and value, and the slopes of a `Free` tangent. The
  window of values is `fitCurveView` of the curve fields of the inspector.
- The logic (selection of keys, commands, snapping, preview with restoring)
  lives in `editor/src` without ImGui; the panel in `editor/ui` only draws
  it.

## Skeletons and IK [done]

Bones, blending of poses, IK and ragdolls work on one skeleton: the bones
are ordinary nodes of the model, and every layer (animation, IK, bodies)
writes their transforms in turn within a frame.

- **Skins from glTF**: a model's skin becomes a skeleton (bones as nodes of
  the model's prefab, so a sword is attached by putting it under a hand
  bone), a nested `SkinData` (the inverse bind matrices and the bone
  names, `skin:Rig`) and a skinned mesh: four bone numbers and weights per
  vertex in a separate stream (`MeshData::skin`, `VertexSkin`), so static
  meshes do not pay for them. The mesh is drawn by its `MeshRenderer`; a
  `MeshSkin` component beside it holds the skeleton and the bone nodes
  (`NodeRef`, so the bones of every copy of the model are its own), and the
  renderer skins it with the bone matrices in a uniform buffer (skinning in
  the vertex shader). A separate component, not a kind of renderer, so
  materials, picking and overrides stay one code, and morph targets come
  the same way as one more component. Animations of the glTF file are
  nested resources of the model (`animation:Run`) with tracks of bone
  transforms.
- **Animations from model files** are nested `AnimationData` of the
  model (`animation:Run`): tracks of `Transform3D` `position`, `scale` and
  `quaternion` (a hidden property: the rotation as x, y, z, w, not shown
  and not saved, so a bone turns by the short arc instead of through Euler
  angles; its track keeps the signs of neighbouring keys together and
  normalises the value). Nodes are named by paths from the root of the
  model, the same names its prefab gives. `LINEAR`, `STEP` and
  `CUBICSPLINE` become `Linear`, `Constant` and `Free`. A model with
  animations gets an `AnimationPlayer` on its root with all of them; which
  one plays is the game's. They loop by default; the model inspector lists
  them with their length and sets `None` or `PingPong` per animation (the
  import setting `animationLoops`).
- **Blending of poses**, needed by IK and by any character: crossfade,
  layers with bone masks (the upper body shoots while the legs run), and
  additive poses (breathing, a hit reaction on top). An animation of the
  player gives a pose (`AnimationPose`: values by target) instead of
  writing; every layer keeps its states (the newest gains weight, the
  older ones lose it) and mixes them as a weighted mean, the rest of a
  weight below 1 coming from what is under the layer. `layers` of the
  player (name, weight, `Override` or `Additive`, a mask of nodes whose
  branches the layer changes) lie over the base one by one; an additive
  layer adds the change of its animation from its first frame. Numbers mix
  linearly, quaternions by the arc (`blendValue`, `addValue`), steps switch
  at half way. Events and `onFinished` come from the newest animation of a
  layer.
- **IK solvers as components on the skeleton's node**, run after the
  animation and before rendering, each with a `weight` to blend it in or
  out: `TwoBoneIK` (a limb: target, pole for the knee or elbow direction),
  `LookAtIK` (head and spine turn toward a target within limits, spread
  over several bones), `AimIK` (a weapon's axis points at a target),
  `ChainIK` (FABRIK for tails, tentacles, cables, with a bend limit
  between links).
- **How it is done** (IK.1): `IkSystem` runs in `systems.update` right
  after `AnimationSystem`. Before solving, it puts every bone back to the
  pose it had before IK, if nobody changed the bone since IK wrote it, so a
  solution never piles up over frames and a partial weight stays put even
  with no animation. `TwoBoneIK` finds the joint by the law of cosines in
  the plane of the root, the target and the pole (`solveTwoBone`), turns the
  root and then the middle bone, and blends their local rotations with the
  weight. `LookAtIK` and `AimIK` turn their bones about one axis, the
  angle shared evenly (a parent carries its children, so the turns add
  up), within `maxAngle` from the animated pose, in two passes, so a
  pointer away from the axis (a gun in a hand) still lands on the target.
- **How it is done** (IK.2): `ChainIK` takes the world positions of its
  bones and solves them by FABRIK (`solveChain`): a pass from the end to
  the target and back from the fixed root, link lengths kept, and after
  every link the angle to the previous one is clamped to `maxBend`; then
  each bone turns so its child lands on the solved point. `FootIK` lives
  on the character's node: from each foot a ray goes down from `rayHeight`
  above it to `maxDrop` below the character's level (above the higher of the foot and that level, so a foot lifted in the animation still finds a lower step), ignoring the
  character itself; the rise of the ground under each foot and the hips
  offset (the lower of the two rises, never up) are smoothed by
  `1 - exp(-smoothing * dt)`, so the result does not depend on the frame
  rate. A leg that swings forward (forward in the axes of the character) also takes the ground `lookAhead` ahead of its foot when it is higher, so the knee lifts before a step instead of the foot dragging over its edge; a foot goes down three times faster than up. The hips node goes down by its offset (a position, restored like
  rotations), each leg reaches its foot's point as a two-bone limb with the knee
  toward the character's forward (a standing leg is almost straight, and
  bending "as it is" would turn the knee aside), and
  the foot turns by the arc from up to the ground's normal. While the
  `CharacterController` is in the air longer than `kGroundGrace` (0.1 s:
  on the edge of a step it loses the ground for a frame or two), the rises
  go back to zero and the legs return to the animation.
- **Foot placement**: `FootIK` casts rays down from each foot through the
  physics world, moves the feet onto the ground and turns them to its
  slope, lowers the hips so the lower foot reaches, and smooths it all so
  stairs do not jitter. Hands on a ledge or a door handle are
  `TwoBoneIK` with a target from a game.

### Ragdolls [done]

- **`Ragdoll`** (on the node of a model, the root of its skeleton): a body
  per part (`parts`: a bone, a capsule, box or sphere in the axes of the
  bone with its center, turn and size, a mass, `swing` and `twist`
  limits), built as a Jolt `Ragdoll`: every body is a joint of a Jolt
  skeleton, parents before children (the nearest bone above that has a
  part), held to its parent by a `SwingTwistConstraint` at the start of
  its bone, twisting about the Y axis of its shape. Jolt evens the masses
  of neighbours (`Stabilize`) and stops parents, children and bodies that
  overlap in the built pose from colliding. The limits count from the pose
  the bones have when the ragdoll enters the scene, the bind pose of a
  model. A body stands where its bone stands (without scale), the shape is
  moved inside the body, so a bone and its body share one pose.
- **`mode`**:
  - `Animated` - the bodies are kinematic and follow the animated pose;
    they push others and rays hit them (a shot in the arm), the bones stay
    as the animation put them;
  - `Powered` - the root body (the hips) follows the animation, the rest
    are dynamic, and the motors of the joints pull each body to its
    rotation relative to the parent in the animated pose, springs with
    `stiffness`, `damping` and `maxTorque` as the muscles of a body chain;
    a hit moves a part and it comes back, the bones follow the bodies;
  - `Limp` - all dynamic without motors: the body falls.
  A change of mode keeps the velocities: from `Animated` to `Limp` the body
  falls with the speed the animation carried it at.
- **Order in a frame**: physics steps first, then animation and IK write
  the pose, then `RagdollSystem` (in `systems.update` after `IkSystem`)
  reads the animated pose of every part bone as the target of the next
  step and, except in `Animated`, writes the bones from the bodies,
  interpolated between the last two steps. A bone unchanged since the
  bodies wrote it keeps its earlier animated pose as the target, the way
  IK restores bones, so a ragdoll with no animation playing does not chase
  its own pose.
- **Parts from a mesh**: `ragdollParts(root, resources, mass)` finds the
  skinned mesh in the branch, takes every vertex into the space of its
  strongest bone in the bind pose and fits a shape to the vertices of each
  bone: a capsule along the longest side when it is clearly longer than
  the others, a box otherwise; the mass is shared by volume. Adding the
  component in the editor fills `parts` this way, "Parts from the skeleton"
  in the inspector builds them again with the same total mass.
- **Bodies of the world**: contacts and queries see a part as the ragdoll
  node with the part number in `Collision::link` and `RaycastHit::link`;
  contacts go to `onCollisionEnter`, `onCollisionStay` and
  `onCollisionExit` of the ragdoll. A `CharacterController` above the
  ragdoll does not collide with its bodies, and queries with that node in
  `ignore` do not see them. From code: `partOf(bone)`,
  `addImpulse(part, impulse, point)` (a hit), `partPosition(part)`,
  `partVelocity(part)`, `setMode`.

## Later

- Morph targets of glTF as one more component beside `MeshSkin`, with
  tracks of their weights.
- A body chain of [physics](physics.md#body-chains-done) drives the bones
  of one bending mesh, as a ragdoll does.
- A state machine resource with transitions by parameters.
- Tracks of material values through `MaterialOverrides`, tracks of whole
  resources (switching a mesh, a texture), audio events.

## Phases (a commit per phase)

### A.1 Resource and interpolation [done]

- `AnimationData` (tracks, keys, events), the `.yanim` loader and writer,
  the resource kind.
- Interpolation by `PropertyValue` type with the segments of `Curve` (its
  Hermite code shared, not copied), colours in linear RGB, angles as
  numbers.
- **Tests**: values between keys match `evaluate` of the same `Curve` for
  every tangent; each component of a vector on its own; step for bool,
  enum and references; colours halfway are the linear mix, not the sRGB
  one; keys 0 and 720 degrees give 360 halfway; a key of a wrong type is
  an error of the track; the file goes through JSON and back keeping
  unknown tracks.

### A.2 Playing [done]

- `AnimationPlayer`, `AnimationSystem` in `systems.update`, resolving
  paths, `None`, `Loop`, `PingPong`, negative speed, events, `onFinished`.
- **Tests**: after `advance` the property has the value of the time; a
  script sees animated values in `onLateUpdate`; a renamed node skips its
  track with one message; an event is called once when a frame jumps over
  it; `stop` keeps the values; a new revision keeps the time.

### A.3 Animation panel [done]

- The panel, the time line, keys and their commands in the history,
  the key button in the inspector, Rec, preview with restoring.
- **Tests** (editor logic): adding, moving and deleting keys are undone;
  Rec adds a key when a property changes; a rotation key of 10 degrees after
  one of 350 is stored as 370; after the preview the scene is not changed;
  snapping of time.

### A.4 Curves and documents [done]

- The curves view; documents: this file (marks [done]), scene (the
  component), project (the format), editor (the panel), the guide
  "Animating a door", README.

### SK.1a Skins: data and import [done]

- `VertexSkin` and `MeshData::skin`, `SkinData` (`skin:Name`), skins of
  the model (`ModelSkin`, `ModelNode::skin`), reading joints, weights and
  skins from glTF, `MeshSkin` set up by the model prefab with the bones as
  nodes of the instance.
- Tests: a skinned glTF gives the bone stream, the skeleton in the import
  scale and the bones of the node; a static mesh has no bone stream; two
  copies of a skinned model each point at their own bone nodes.

### SK.1b Skinning in the renderer [done]

- A second vertex stream in the RHI, skinned variants of surface shaders
  (and of the depth variant for shadows) through `standardVertex()`, the
  bone matrices of a draw in a uniform buffer, bounds that follow the
  bones.
- Tests: a skinned column bends with its bone (on OpenGL) and its shadow
  too; a static mesh is drawn as before; a game's own surface shader is
  skinned with no change.

### SK.1c Animations from glTF [done]

- Animations of the file as nested resources (`animation:Run`) with
  tracks of bone transforms, rotations of bones as quaternions, the
  animations of a model offered to its player.
- Tests: a glTF animation of bones plays and moves the bone nodes; a
  rotation between two keys goes the short way.

### SK.2 Blending of poses [done]

- Crossfade, layers with bone masks, additive poses.
- Tests: halfway through a crossfade a bone is halfway between the poses;
  a masked layer changes only its bones; an additive pose of zero weight
  changes nothing.

### SK.3 The animation corner of the showcase [done]

A scene "Animation yard" of the showcase, through a portal from the
village, with a sign by every place:

- a door, a lift and a lamp animated by `.yanim` files made in the
  Animation panel (keys, curves, an event playing a sound);
- a character with a skeleton: idle, walk, run, crouch, crouched walk and
  jump from glTF, driven by the player's input with crossfades, an upper
  body layer (waving while walking) and an additive breathing pose;
- a row of the same character playing each animation on its own, for a
  look at every clip.
- The character is the engine's own crash-test dummy: capsule parts (head,
  chest, pelvis, arms, legs) in one skinned mesh, each part on its bone,
  with its animations keyed by a Blender script in `tools/`
  (`tools/make_dummy.py`), which writes `Dummy.glb` into the showcase. The
  script is in the repository, so the dummy is rebuilt and changed like
  code, and nothing of other authors needs a licence.
- A test plays the yard: the door reaches its open angle, the character's
  bones move with walk, a crossfade passes through both poses.

### IK.1 Limbs, look and aim [done]

- `TwoBoneIK` with a pole, `LookAtIK` with limits spread over bones,
  `AimIK`, weights.
- Tests: a reachable target is reached by the end bone exactly; an
  unreachable one stretches the limb straight toward it; the knee bends
  toward the pole; look-at stops at its limit; weight 0 leaves the
  animated pose.

### IK.2 Chains and feet [done]

- `ChainIK` (FABRIK with limits), `FootIK` with rays, slope, hips and
  smoothing.
- Tests: a chain reaches a target within its length and respects its
  limits; on a step one foot stands higher and the hips go down by the
  difference; on a slope the foot turns to the normal; standing still on
  stairs the feet do not move between frames.

### RD.1 Ragdolls [done]

- A ragdoll from the skeleton of a model with one command (a capsule or
  box body per bone, `SwingTwist` joints with limits between them, Jolt
  `Ragdoll`), tuned in the inspector; motors that follow the animated pose
  with a strength, so a character reacts to hits and stays on its feet;
  turning them off (or blending from the animated pose) drops it limp; the
  bones follow the bodies.
- Tests: a ragdoll made from a test skeleton has a body per bone and a
  joint per parent link within its limits; with motors off it falls and
  comes to rest on a floor; with full motors it keeps the animated pose
  within a tolerance; a hit with motors on moves it and it returns.

### IK.3 Documents [done]

This file (marks [done]), the guide "A character that walks on stairs",
README.

