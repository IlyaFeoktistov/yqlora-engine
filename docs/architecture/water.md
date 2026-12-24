# Water

[Русская версия](water.ru.md)

Lakes, rivers and the sea: the surface itself is a game's material on a
plane, as the engine already allows; the engine adds what a material
cannot do alone - floating, being under water, splashes and the height of
waves known to code.

Status marks: see [README](README.md).

## Decisions [planned, after the MVP]

After post-processing (the depth and the colour of the scene in a shader,
volumes) and audio.

- **The surface is content.** A water surface is a mesh with a material.
  The engine gives a `Water` shader template (not a fixed shader): waves
  as a sum of Gerstner waves, colour by depth through the depth of the
  scene, refraction through a copy of the scene colour, foam where the
  depth is small, reflections from the environment. A game changes it or
  writes its own; a cartoon water is a few lines.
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
  `flowAt(position)`; events `onBodyEntered(body, speed)`.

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

### WT.3 The shader template and under water

- The `Water` template with depth colour, refraction and foam, the
  underwater record and audio low-pass, "Create > Water".
- Tests: a camera below the surface gets the underwater record and above
  it does not; the template compiles and draws a shallow area lighter than
  a deep one.

### WT.4 Documents

This file (marks [done]), physics (buoyancy), materials (the template),
the guide "A lake with a boat", README.
