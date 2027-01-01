# Water

[Русская версия](water.ru.md)

Lakes, rivers and the sea: the surface itself is a game's material on a
plane, as the engine already allows; the engine adds what a material
cannot do alone - floating, being under water, splashes and the height of
waves known to code.

Status marks: see [README](README.md).

## Decisions [planned]

In step 20 of the MVP together with [vehicles](vehicles.md): the sea with
a sailing ship in the showcase needs floating and waves. It stands on
post-processing (the depth and the colour of the scene in a shader,
volumes) and audio.

- **The surface is content.** A water surface is a mesh with a material.
  The engine gives a `Water` shader template (not a fixed shader): waves
  as a sum of Gerstner waves, colour by depth through the depth of the
  scene, refraction through a copy of the scene colour, foam where the
  depth is small, reflections from the environment. A game changes it or
  writes its own; a cartoon water is a few lines.
- **The shore draws itself.** The surface lies at the water level and
  goes under the ground past the shore; the ground is opaque and nearer to
  the camera, so the depth test cuts the water exactly along the line
  where the level meets the relief, whatever its shape, and a shore dug
  by a terrain brush moves the line with it. The soft edge (lighter
  shallows, foam, transparency at the waterline) comes from the depth
  difference between the scene and the surface in the template.
- **Three kinds of surface**, all with the same material and `WaterBody`:
  - **A plane** larger than the hollow (the built-in plane grid): a pond
    or a lake in a pit, where the ground around is higher than the water.
  - **`WaterSurface`** fills a closed [spline](splines.md) of its node
    with a flat mesh at the water level: a pond on a slope or a hill,
    where a large plane would hang over lower ground. The outline is
    triangulated by earcut (mapbox `earcut.hpp`, ISC, header-only, into
    `licenses.txt`) and filled with a grid of `cellSize` so waves bend
    it; the outline is drawn with a margin under the shore. The mesh is
    made by code (`Node::generated`, as `SplineMesh`), not saved, and
    rebuilt when the spline changes.
  - **`OceanSurface`**, the sea up to the horizon: a grid around the
    camera in rings (clipmap), fine near and twice as coarse in each next
    ring, every ring moved in steps of its own cell, so vertices do not
    crawl over the waves; past the last ring a flat skirt to the horizon.
    Wave displacement fades with distance, where the look is held by the
    sky reflection, Fresnel and the [atmosphere](rendering.md). The
    `WaterBody` of the sea is infinite.
- **Waves calm down at the shore.** A `WaterBody` bakes the depth of the
  bottom under its area once (a depth view from above of the terrain and
  static meshes into a texture of `shoreResolution`, baked again by
  `bakeShore()` or the button in the inspector, saved next to the scene
  as a small resource). Waves are lower where it is shallow and their
  crests turn towards the shore (surf), foam grows where the depth is
  small. `waterHeightAt` reads the same map, so a boat at the shore rocks
  on the drawn waves.
- **Ocean waves by spectrum (FFT)** [planned, after compute shaders]: a
  repeating displacement texture of a few hundred metres computed from
  the spectrum of the sea (Tessendorf), two or three scales blended to
  hide the repeat; behind the same `WaterBody` description of waves,
  with `waterHeightAt` reading back the CPU copy of the spectrum.
- **One description of waves for the GPU and the CPU**: a `WaterBody`
  component holds the waves (direction, length, height, speed per wave)
  and gives them to the material as values; `waterHeightAt(position)` in
  code computes the same sum, so a boat bobs exactly on the drawn waves.
  The shader includes `<yqlora/waves.glsl>` with the same formula.
- **`WaterBody`**: a node with a shape (`Box`, or infinite for the sea),
  the water level, density and flow (a river current as a vector).
  Rigid bodies inside it float: Jolt's buoyancy impulse
  (`ApplyBuoyancyImpulse`) by the submerged volume of their shapes, with
  linear and angular drag in water; the current pushes them.
- **Under water**: a camera below the surface of a water body enters its
  `underwater` post-processing record (fog colour, blur, distortion) as a
  volume would, and a low-pass of the audio bus it names; events
  `onEnterWater` and `onExitWater` for a node with a character controller
  (to swim) or a body.
- **Splashes** are events with the point and the speed of the entering
  body; the particles and sounds are the game's.

## Where the engine ends and the game begins

The engine gives floating, currents, being under water, the wave height in
code and the shader template. How water looks, splashes and sounds, and
how a character swims, is the game.

## From code

- `WaterBody`: every property, `waterHeightAt(position)`, `contains(point)`,
  `flowAt(position)`, `depthAt(position)` (the baked bottom), `bakeShore()`;
  events `onBodyEntered(body, speed)`.
- `WaterSurface` and `OceanSurface`: every property; `WaterSurface::rebuild()`.

## Phases (a commit per phase)

### WT.1 Water bodies and floating

- `WaterBody`, buoyancy and drag through Jolt, the current, events of
  entering and leaving.
- Tests: a box lighter than water floats at the depth its density gives;
  a heavier one sinks; a current carries a floating box along it; entering
  fires once with the speed.

### WT.2 Waves

- Waves in `WaterBody`, `waves.glsl`, `waterHeightAt`, floating on waves.
- Tests: `waterHeightAt` equals the height the shader draws at the same
  point and time (on OpenGL, read back); a floating box rises and falls
  with a wave.

### WT.3 Surfaces and the shore

- `WaterSurface` (closed spline, earcut, grid fill, margin),
  `OceanSurface` (rings around the camera, steps, skirt, fading waves),
  the baked bottom depth and calm waves in shallows, "Create > Water >
  Pond by spline" and "Sea".
- Tests: the mesh of a star-shaped closed spline covers its inside and
  nothing outside (points tested against the outline); a moved spline
  rebuilds it; the rings of the sea keep their vertices in place while
  the camera moves less than a cell and stay without gaps between rings;
  a wave is lower over a shallow baked bottom than over a deep one, the
  same in `waterHeightAt` and on OpenGL.

### WT.4 The shader template and under water

- The `Water` template with depth colour, refraction and foam, the
  underwater record and audio low-pass, "Create > Water".
- Tests: a camera below the surface gets the underwater record and above
  it does not; the template compiles and draws a shallow area lighter than
  a deep one.

### WT.5 Documents

Together with VH.7 of [vehicles](vehicles.md).

This file (marks [done]), physics (buoyancy), materials (the template),
the guide "A lake with a boat" (a pond in a pit, a pond by spline, the
sea with surf), README.
