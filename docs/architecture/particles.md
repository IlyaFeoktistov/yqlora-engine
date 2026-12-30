# Particles

[Русская версия](particles.ru.md)

Fire, smoke, sparks, dust, rain: many small short lived objects that a
`ParticleEmitter` creates, moves and draws. How to make effects in the
editor: the guide [fire and smoke](../guide/fire-and-smoke.md).

Status marks: see [README](README.md).

## Decisions [done]

Particles are in the MVP (after the run-time settings UI.10, before audio); the module `Noise` came
with [noise](noise.md) (N.4a).

- **Simulated on the CPU, drawn with instancing.** The RHI has no compute
  shaders on OpenGL 3.3, so the first version moves particles in C++
  (arrays by field, no object per particle) and draws all particles of an
  emitter in one instanced draw. A GPU simulation comes with a backend that
  has compute shaders, behind the same component and resource.
- **Three parts, each on its own**: the effect resource `.yparticles`
  (what an emitter does: shape, rates, curves, look), the `ParticleEmitter`
  component (which effect, playing, its own particles), the drawing in the
  render graph. The resource knows nothing about the scene, the emitter
  knows nothing about the GPU.
- **Behaviour is a list of modules** in the resource, each with its own
  fields, as records in the registry: a new module is a new record and a
  function, nothing else changes. The inspector shows the list with
  checkboxes and folds.
- **Values that change over a lifetime are curves and gradients**, one type
  each (`Curve`, `Gradient`), shared with animation and noise later; a value
  can be a constant, a random range or a curve.
- **Particles are drawn by materials.** A particle shader is an ordinary
  `.yshader` with `#include <yqlora/particles.glsl>`: it gets the instance
  data (position, size, rotation, colour, age) and builds a quad facing the
  camera. Built-in `Particle Unlit` (additive or alpha) and `Particle Lit`.
  Transparent particles are sorted back to front per emitter.
- **Play and editor**: an emitter plays in Play and, when selected, in the
  editor viewport (preview with restart, pause and speed buttons), without
  changing the scene.
- **Deterministic by seed**: an emitter with a fixed `seed` gives the same
  particles on every run with the same steps, so tests can check them.

## Effect resource

A `.yparticles` file (JSON, `FileFormat` version 1):

```json
{
    "duration": 2.0,
    "loop": true,
    "maxParticles": 1000,
    "space": "World",
    "material": "9bf87a121dc2ad5c",
    "render": "Billboard",
    "modules": [
        {"type": "Emission", "enabled": true, "rate": {"mode": "Constant", "constant": 50},
         "bursts": [{"time": 0.0, "count": 20}]},
        {"type": "Shape", "shape": "Cone", "angle": 25, "radius": 0.2},
        {"type": "Start", "lifetime": {"mode": "Range", "min": 1.0, "max": 2.0},
         "speed": {"mode": "Range", "min": 2.0, "max": 4.0}, "size": {"constant": 0.2},
         "color": {"color": [1, 0.8, 0.4, 1]}},
        {"type": "Gravity", "scale": 0.3},
        {"type": "ColorOverLifetime", "gradient": {
            "colors": [{"time": 0, "color": [1, 1, 1]}, {"time": 1, "color": [1, 0.2, 0]}],
            "alphas": [{"time": 0, "alpha": 1}, {"time": 1, "alpha": 0}]}},
        {"type": "SizeOverLifetime", "curve": {"keys": [{"time": 0, "value": 0.5}, {"time": 1, "value": 1.5}]}}
    ],
    "version": 1
}
```

- Modules of the first version: `Emission` (rate per second and per metre
  moved, bursts), `Shape` (point, sphere, hemisphere, cone, box, circle,
  edge, a mesh surface, the spline on the emitter's node), `Start` (lifetime, speed, size, rotation, colour),
  `Gravity`, `Drag`, `VelocityOverLifetime`, `ColorOverLifetime`,
  `SizeOverLifetime`, `RotationOverLifetime`, `Noise` (turbulence: a velocity
  on top of its own from a [noise](noise.md), shared from a `.ynoise` or
  its own settings, a noise per axis, `strength` m/s over the lifetime;
  the pattern flows at `scroll` m/s by the time since the effect started,
  without a jump at a new cycle), `Collision` (with planes and with the
  colliders of the physics world, by layer mask, through ray casts),
  `SubEmitter` (another effect on birth or
  death of a particle), `SpriteSheet` (frames of a texture over the
  lifetime).
- Every number of a module is a `ParticleFloat` (`Constant`, `Range` - a
  random value between `min` and `max`, `Curve`) and a colour a
  `ParticleColor` (`Constant`, `Range` between two colours, `Gradient`).
  The time of a curve is a share: for the start values the share of the
  effect's `duration` when the particle is born, for values over the
  lifetime the share of the particle's life. Fields missing in the file
  take their defaults; the writer writes them all.
- A module is a record (`EmissionModule`, `ShapeModule`, ...) with its name
  in the file (`kModuleName`) and functions for what it does (`emit` - how
  many to give birth to, `spawn` - start values, `update` - a step of the
  living ones); the list of types is `particleModuleTypes()`, and modules
  run in its order, not in the order of the file. A new module is a
  record, a function and a line in that list. In the resource a module is
  its type, `enabled` and the values of its record's fields, so the file,
  the inspector and the search for references of a build take the fields
  from the record's description.
- `Collision` works on the path of a particle over a step, after all
  velocities: against its own planes (a point and a normal in the world)
  or against the colliders of the physics world by a ray
  (`PhysicsWorld::raycast` by a layer mask; the simulation gets the ray
  as a function in `ParticleFrame` and knows nothing about physics). The
  velocity into the surface bounces back by `bounce`, along it loses
  `dampen`, a hit takes `lifetimeLoss` of the whole life; the radius is
  half the size times `radiusScale`. The cost is a ray per moving particle
  per step in the `World` mode.
- `SubEmitter` gives birth to `count` particles of another effect where a
  particle is born, dies or hits (`Birth`, `Death`, `Collision`), with a
  share of its velocity. The emitter keeps a simulation per sub emitter in
  world space; its particles take the shape, start values and steps of
  that effect, not its emission, and its own sub emitters do not run (one
  level). They are drawn with the material of their effect.
- Shapes are in the node's axes, their axis is +Y: a cone opens up, a
  circle lies in XZ.
- `space`: `World` (particles stay where they were born when the emitter
  moves) or `Local` (they move with the node).
- `texture`: the picture of a particle over the texture of the material
  (its `baseColorMap`): putting a texture here is enough to get sparks,
  smoke or leaves, no material of one's own. `material` is for the look
  itself: the built-in `Particle` (alpha), `Particle Additive`, `Particle
  Lit`, or a material of a game's particle shader.
- `render`: `Billboard` (faces the camera), `StretchedBillboard` (along
  the velocity), `HorizontalBillboard`, `Mesh` (an instanced mesh per
  particle).
- A module whose type is unknown is kept in the file unchanged and skipped
  with one message, as unknown tracks of an animation.

## Emitter

- `ParticleEmitter` properties: `effect`, `playOnStart`, `seed` (0 means a
  new seed each play), `simulationSpeed`, `prewarm` (a looping effect
  starts as if it had played one `duration`).
- Methods: `play`, `stop` (no new particles, the living ones finish),
  `clear`, `emit(count)` (at once, without `play`), `isPlaying`, `isAlive`,
  `particleCount`; registered, so scripts in every language get them. For
  drawing and tests: `particles()` (the arrays of the living particles in
  the space of the effect), `particlesToWorld()`, `bounds()`.
- The simulation (`ParticleSimulation`) knows nothing about the scene:
  the node's matrix, the gravity of the world and the resources come per
  step, so the editor preview runs it too. Particles born inside a step are
  spread over it, between the previous and the current position of the
  node, so a fast object leaves an even trail and not clumps per frame.
  Random values come from the engine's own PCG32 (`math/Random`): the
  same on every platform.
- Simulation runs in `systems.update` (`ParticleSystem`), after `onUpdate`
  of scripts, on game time: pause and time scale apply.
- Bounds of the living particles are kept per emitter for culling and
  picking in the editor.

## Drawing

- RHI: instanced draws (`drawInstanced`, `drawIndexedInstanced`) and
  per-instance vertex inputs in the pipeline description; the OpenGL
  backend (`glDrawArraysInstanced`, `glVertexAttribDivisor`).
- A particle shader includes `<yqlora/particles.glsl>`: the `Particles`
  block of the emitter (from the space of particles to the world, the grid
  of a sprite sheet, `stretch`, the render mode), the instance inputs
  (`ParticleInstance`: position and size, colour, velocity and rotation,
  frame and the share of life, locations 4 to 7 after the mesh inputs) and
  `particleVertex()`, which builds the quad from `gl_VertexIndex` or takes
  the mesh vertices. Built in: `Particle Unlit` (colour, intensity, an
  exposure weight 0 by default, so an effect is seen at once whatever the
  camera exposure) and `Particle Lit` (lit by the lights and the sky with
  shadows, the quad facing the camera; the light is taken at the vertices
  of a particle with `surfaceLight` and the pixel only multiplies it by
  the colour and adds fog: over a quad it is nearly even, and in layers of
  smoke a full light per pixel is costly); the materials `Particle` (alpha),
  `Particle Additive` and `Particle Lit` with the built-in texture `Default
  Particle`, a white circle with soft edges. An effect
  without a material uses `Particle`.
- Materials get the blend `additive` beside `opaque` and `transparent`.
- Extract copies the particles of every living emitter into
  `FrameData::particleInstances` with a `ParticleDrawItem` per emitter;
  Prepare culls emitters by their bounds and the layer mask, the opaque
  ones are drawn after the opaque meshes, the others after the transparent
  meshes, far emitters first. Inside an emitter with alpha blending the
  particles are sorted back to front from each view's camera; additive and
  opaque ones are not sorted. The instances go to the frame's vertex ring
  and an emitter is one instanced draw.
- `StretchedBillboard` is longer than its size by the speed times the
  effect's `stretch` seconds; `HorizontalBillboard` lies in XZ turned by
  its rotation; `Mesh` draws the effect's `mesh` per particle, turned around
  Y and scaled by the size.
- Transparent emitters are drawn after all transparent meshes, not mixed
  with them by distance (a TODO in the code: one list of transparent items
  for both).
- Soft particles (fading near opaque surfaces) need the depth of the scene
  as a texture; they come with post-processing.

## Editor

- "Create resource > Particle effect" in Files makes the starting effect
  (`newParticleEffect`: emission, a cone, start values, fading out);
  "Create resource > Particle shader" makes a shader from the template.
  The inspector of the effect shows its fields, then the modules: each
  with its checkbox, a fold with its fields and a delete button, and "Add
  module" with the modules the effect does not have yet. Edits go into
  the resource at once and into the file when finished, as with
  materials. Fields inside records follow their `shownWhen` too (a
  `ParticleFloat` shows only what its mode uses).
- The emitters of the selected node and its children play in the
  viewport without Play (`ParticlePreview`, stepping them with
  `ParticleEmitter::advance`); an effect that ends starts again. A panel
  at the bottom left gives restart, pause, speed (up to 4 times) and the
  particle count. It is the state of particles, not an edit: nothing goes
  to the history or the file, and the particles go when the selection
  changes or Play starts. The bounds of the living particles are drawn as
  a box (`ParticleGizmo`).
- Curve and gradient fields are widgets of their own in `editor/ui`, the
  logic of editing keys in `editor/src`; the animation panel uses the same
  curve logic.

## Where the engine ends and the game begins

The engine simulates and draws particles and gives the modules, the
emitter, the effect resource, the particle shaders and the editor of
effects. The game makes the effects (fire, smoke, sparks, rain), decides
when an emitter plays (`play`, `emit` from a script or an event) and may
draw particles with its own `.yshader`. Ready effects are content of a game
or of a template, not code of the engine.

## Phases (a commit per phase)

### P.1 Curves, gradients, instancing [done]

- `Curve` (`math/Curve`): keys of time and value with tangents; a key
  says how the curve leaves and enters it (`Auto` - smooth through the
  neighbours, `Linear`, `Constant` - a step, `Free` - its own in and out
  tangents); a segment is a cubic Hermite, outside the keys the curve
  keeps the end values. `Gradient` (`math/Gradient`): colour keys (linear
  RGB) and alpha keys apart, `Blend` or `Fixed` between keys. Both are
  records, so the inspector and the files take them as they are.
- RHI instancing: `PipelineDesc::instanceLayout` (inputs per instance),
  `setInstanceBuffer`, `drawInstanced` and `drawIndexedInstanced`; the
  OpenGL backend (`glVertexAttribDivisor`, `glDrawArraysInstanced`,
  `glDrawElementsInstanced`); the test device records them and checks the
  contract (an instance layout needs an instance buffer).
- **Tests**: curve values between keys for every tangent mode, the ends,
  one key and none; gradient colours in linear RGB and alpha apart,
  `Fixed` steps; the test device refuses an instanced draw without its
  buffer; on OpenGL: 100 instances of a quad give 100 squares at their
  offsets.

### P.2 Simulation [done]

- `.yparticles` loader and writer, modules of the first version (without
  `Collision` with physics and `SubEmitter`), `ParticleEmitter`,
  `ParticleSystem`, seed, prewarm.
- **Tests**: the same seed gives the same particles; `maxParticles` is
  never exceeded; a burst of 20 gives 20; particles die after their
  lifetime; `world` space keeps particles when the node moves, `local`
  moves them; a paused game moves nothing.

### P.3 Drawing [done]

- `<yqlora/particles.glsl>`, `Particle Unlit` and `Particle Lit`, instance
  data in Extract, sorting, the four render modes.
- **Tests**: on OpenGL an emitter with one particle draws one quad facing
  the camera; additive particles add up; alpha particles are drawn back to
  front.

### P.4 Editor, sub emitters, documents [done]

Done in four commits: P.4a creating effects and particle shaders in
Files, the inspector with modules, curve and gradient fields, the
effect's `texture` and the built-in `Default Particle`; P.4b the preview
in the viewport with its panel and the bounds gizmo; P.4c `Collision`
with planes and the physics world and `SubEmitter`; P.4d the documents:
this file, rendering (the particle pass), project (the format), the guide
[fire and smoke](../guide/fire-and-smoke.md) (its code example is checked
by compiling it), README.
