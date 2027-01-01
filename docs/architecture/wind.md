# Wind

[Русская версия](wind.ru.md)

One wind for the whole scene: grass, trees, cloth and particles sway
together, from the same zones and the same gusts. Wind is a field of
velocity in the world; whoever needs it reads it.

## Decisions [done]

- **One field, many readers.** `WindSystem` (a scene system) knows the
  wind zones and answers `velocityAt(position)` in metres per second.
  Cloth, particles, vegetation and the game read it; none of them has its
  own wind settings. A new reader adds nothing to the system.
- **Zones are components.** `WindZone` on a `Node3D`: the shape of the
  zone, a base speed along the node's forward axis, turbulence and gusts.
  The scene's wind at a point is the sum of the zones that cover it,
  each weighted by the edge of its shape. Without zones there is no wind.
- **Gusts and turbulence are noise.** Gusts are a slow noise over time
  that travels downwind (the strength rises and falls), turbulence a noise
  over space that the wind carries along (the direction wobbles from place
  to place), both from
  [noise](noise.md) (N.1 in code, N.3 in shaders), so the CPU and the GPU
  compute the same wind from the same seed.
- **The GPU gets the same field.** A frame carries up to `kMaxWindZones`
  (8) zones in the `Frame` block: the global ones first, then the nearest
  to the viewer's camera (`extractWind`). The block is shared by every
  pass of the frame, so shadows, the depth prepass and motion vectors bend
  vegetation as the colour pass does, and each window (scene, game) has
  its own frame with its own nearest zones. `#include <yqlora/wind.glsl>`
  gives `windVelocity(worldPosition)`, `windVelocityAt(position, time)`,
  `windBend(position, root, flexibility)` and `windBendAt(..., time)`. The
  weight by the edge of the shape is the shared `<yqlora/zone.glsl>`, which
  the fog volumes use too. The formula is written twice, in GLSL and in C++, and a
  test on OpenGL draws `windVelocity` at a hundred points into a float
  target, reads it back and compares it with `velocityAt`.
- **Time in shaders.** The `Frame` block gets `time` (game time since the
  scene started: it stops on pause and follows the time scale),
  `unscaledTime` (by the clock, without the scale) and `previousTime`
  (`time` of the previous frame: motion vectors of vertices moved by time),
  as floats; the wind and every animated material use
  them. They are not wrapped: a wrap would be a jump in every animated
  material, while a float keeps steps under 1 ms for two hours and under
  8 ms for a day, below one frame.

## Wind zone (`WindZone`) [done]

- `shape` - the common zone shape (`ZoneShape`, as for the sound zones
  and the volumes): `Global` (everywhere, the default), `Sphere`
  (`radius`), `Box` (`size`); `blendDistance` - the width of the edge
  outside where the zone dies down.
- `speed` (m/s) along the node's forward axis (`-Z`), a negative one blows
  backwards; with `radial` the zone blows outward from the node's centre
  instead (an explosion, a helicopter's downwash; a negative speed pulls
  in).
- `turbulence` (0 to 1: the share of the speed the direction wobbles by)
  and `turbulenceScale` (metres per wobble).
- `gustStrength` (a share of the speed added at the peak of a gust),
  `gustFrequency` (gusts per minute on average), `gustScale` (the size of
  a gust in metres). A gust moves downwind with the zone's speed, so
  neighbouring trees bend one after another, not all at once.
- `seed`.
- A zone's values change on the fly and act from the next frame.

## Wind field [done]

`WindSystem::velocityAt(position)` sums the zones at the scene's game time
(`GameTime::elapsed`): on pause and at time scale 0 the field stands
still. A zone at a point:

- **Stream** - the direction (the node's `-Z` axis, or away from the
  centre for `radial`) times `speed`, times the weight of the shape at the
  point.
- **Gust** - the zone's OpenSimplex2 noise at a point (across the wind
  divided by `gustScale`; time minus the travel of the air from the node
  to the point, times `gustFrequency` per second). A value from 0 to 0.5
  smoothly raises the gust from nothing to full strength, below zero is a
  lull; the stream grows `1 + gustStrength * gust` times. Because of the
  travel of the air a point downwind gets the same gust later by its
  distance over the speed. A `radial` zone has nothing across the wind: a
  gust goes as a ring from the centre.
- **Turbulence** - three values of the same noise at the point the wind
  carries along (`point - flow * time`, divided by `turbulenceScale`),
  taken far apart, times `turbulence * |speed|`: the pattern of eddies
  drifts downwind.
- The noise has frequency 1: the scales divide the coordinates
  themselves, so the shader (WD.2) repeats the formula with FastNoiseLite
  GLSL and the same seed.

## Readers

- **Vegetation** [done] (see [terrain](terrain.md)): the standard shader
  bends vertices in `standardVertex(windFlexibility)` by the material's
  "Wind Flexibility" field (`windFlexibility`, 0 stands still, 1 is grass).
  The root is the origin of the instance (terrain details, `Foliage`,
  instanced groups) or of the object; the plant bends whole by the wind at
  its root by an angle from the wind speed (0.08 radian per 1 m/s at
  flexibility 1, at most 1.2) and flutters around it (by a third of the
  lean, 1.6 times a second, each root with its own phase); the bottom of a
  stem bends less than the top (it hardly bends below 0.1 m above the
  root), and the point goes down so the stem keeps its length. Motion vectors take the bend of the previous frame by
  `previousTime`, so TAA does not smear the swaying. An own surface shader
  calls `standardVertex(flexibility)` or `windBend` itself.
- **Cloth** [done] (see [cloth](cloth.md)): a force on each face by the wind
  velocity relative to the face, along its normal.
- **Particles** [done] (see [particles](particles.md)): a `Wind` module
  pulls the particle's velocity toward the wind at its point with the rate
  `influence` (per second), as air drag does: `v = w + (v - w)
  e^(-influence dt)`, independent of the frame length. The wind is turned
  into the effect's axes, so local space works too.
- **Rigid bodies** are not blown by default: wind on a crate is a rule of
  a game. A game reads `velocityAt` and applies a force (`addForce`).

## From code [done]

`wind().velocityAt(position)` from a script; all properties of
`WindZone`. A game makes a storm by raising the `speed` of the global zone
over time, and calm by turning the zones off.

## Editor

- A zone's gizmo [done]: its shape with the edge and an arrow of its
  direction with the length of its speed (six arrows from the centre for
  `radial`).
- "Wind" channel of the "Gizmos" menu (`wind.field`) [done]: arrows of the
  wind on a 4 m grid around the window's camera (fixed in the world, not
  following the camera), as long as the air travels in half a second.
  Systems get the window's camera in the debug request
  (`DebugRequest::viewer`) next to the channels.
- The edited scene runs its own clock (`GameTime`, without steps of the
  systems) [done], so grass sways in the editor too; the "Animate
  materials" button of the scene view
  (`EditorSettings::viewportAnimateMaterials`) stops it (for screenshots
  and for comparing).

## Where the engine ends and the game begins

The engine gives the wind field, its zones and gusts, the same wind on the
CPU and the GPU, and the engine's readers: vegetation, cloth, particles.
Whether wind pushes bodies, slows a character or carries a sailboat is the
game, reading the same field.

## Phases (a commit per phase)

### WD.1 Time in shaders and the wind field [done]

- `time` and `unscaledTime` in the `Frame` block; `WindZone`,
  `WindSystem` with `velocityAt`, gusts and turbulence by noise; the zone
  gizmo and the field channel.
- Tests: without zones the wind is zero; a global zone gives its speed
  along the node's forward axis; a sphere zone fades to zero over its
  `blendDistance`; two zones add; `radial` blows away from the centre; gusts
  with the same seed give the same strength over time and stay within
  `gustStrength`; a point downwind gets the same gust later by its
  distance over the speed; on pause the gusts stop.

### WD.2 Wind on the GPU [done]

- The nearest zones in the `Frame` block, `wind.glsl` with `windVelocity`
  and `windBend`, time in the edited scene and "Animate materials".
- Tests: on OpenGL, `windVelocity` drawn at a hundred points and read back
  equals `velocityAt` within tolerance; more zones than `kMaxWindZones`
  keep the global ones and the nearest to the view's camera; a material
  with `windBend` compiles with the standard library; with "Animate
  materials" off `time` of the edited scene stays still. Vegetation's
  shaders (details and instances, FO.1b and FO.2) take `windBend` here; a
  grass blade in a 5 m/s wind leans downwind, a stiffer one less.

### WD.3 Readers and documents [done]

- The `Wind` particle module, the [Wind](../guide/wind.md) guide, this file. The
  wind force of cloth is in [CL.2](cloth.md#cl2-wind-air-and-the-budget-done).
- Tests: a still particle with `influence` 1 in a 5 m/s wind approaches
  the wind's velocity as `1 - e^-t`; a particle with `influence` 0 does not
  feel it.
