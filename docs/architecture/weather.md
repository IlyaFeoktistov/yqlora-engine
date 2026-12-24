# Time of day and weather

[Русская версия](weather.ru.md)

A clock of the game world that moves the sun, the moon and the stars, and
weather that changes clouds, fog, wind, rain, snow and how wet the world
looks, smoothly from one state to another.

Status marks: see [README](README.md).

## Decisions [planned]

The time of day (WE.1) is in the MVP right after post-processing: the
clock, the sun, the moon and nights need nothing else. The weather (WE.2
to WE.4) comes after the MVP, after wind (rain and snow fall with it,
clouds move with it); rain and snow are [particles](particles.md).

- **Two parts, each on its own**: `TimeOfDay` (the clock and the sky
  bodies) and `Weather` (the state of the air). A game may use one without
  the other: a fixed sunset with rain, or a day cycle without weather.
- **`TimeOfDay`** is a component of the scene's environment node: the
  time (hours), the day of the year, the latitude and the north direction,
  so the sun's path is the real one for a place (a low winter sun in the
  north), or a simple arc for games that do not care; `daySpeed` (game
  minutes per real second, 0 stops the clock). It drives the existing
  `DirectionalLight3D` of the sun and the atmosphere: the light's colour
  and strength come from the atmosphere's transmittance, not from a table,
  so dusk is right by itself. A moon light (phase by the day, its own
  strength) takes over at night; stars and the moon disc are drawn by the
  sky shader. Events `onHour`, `onSunrise`, `onSunset`.
- **Weather states are resources**, `.yweather`: cloud cover and their
  speed (a cloud layer of the sky shader, noise based), fog density and
  colour, wind strength and gusts (setting the global wind of
  [wind](wind.md)), rain and snow intensity, wetness, snow cover, and an
  optional post-processing record (a grey rainy grading). Values of a
  state are records, blended by the registry like post-processing
  settings, so a new value is one field.
- **`Weather`** on the environment node: the current state, `transitionTo
  (state, seconds)`, and zones: a `WeatherVolume` (a shape and a blend
  distance, like a post-processing volume) makes a dry cave or a snowy
  peak inside a rainy valley.
- **Rain and snow are particle effects around the camera**: the weather
  holds an effect per kind and scales its rate by the intensity; the
  emitter follows the camera in a box, so the fall is everywhere without
  covering the level with particles. Particles stop at roofs: the
  `Collision` module with the physics world, or an occlusion height map
  rendered from above (cheaper, the default), so it does not rain inside.
  Splashes on the ground are a sub emitter, ripples on puddles are decals.
- **Wet and snowy surfaces**: global shader values (`wetness`,
  `snowCover`) read by `standard.glsl`: wet surfaces get darker base
  colour and lower roughness, puddles fill hollows by a puddle mask of
  the material; snow covers surfaces facing up by `snowCover` and the
  material's snow mask. A game's shader reads the same values.
- **Sound** of rain and wind is the game's: the weather gives the
  intensities to read.

## Where the engine ends and the game begins

The engine runs the clock, the sky bodies, weather states with blending
and zones, rain and snow, and wet and snowy surfaces. Which weather a
game has, when it changes (a forecast, a story beat) and how it sounds is
the game.

## From code

- `TimeOfDay`: `time`, `day`, `daySpeed`, `sunDirection()`, `isNight()`;
  events.
- `Weather`: `state()`, `transitionTo`, `current()` (the blended values);
  `WeatherVolume` properties.

## Phases (a commit per phase)

### WE.1 Time of day

- `TimeOfDay`, the solar path by latitude and day, the sun light from the
  atmosphere, the moon with phases, stars and the moon in the sky shader,
  events.
- Tests: at noon on the equator at an equinox the sun is overhead; at
  latitude 60 in winter the noon sun is lower than in summer; the sun
  light at sunset is redder and weaker than at noon; `onSunset` fires once
  per day; `daySpeed` 0 stops the clock.

### WE.2 Weather states and zones

- `.yweather`, blending of states by the registry, `transitionTo`, the
  cloud layer, fog, the global wind, `WeatherVolume`.
- Tests: halfway through a transition each value is halfway; a camera
  inside a dry volume gets its values; wind strength from the weather
  reaches the wind field.

### WE.3 Rain and snow

- Effects around the camera scaled by intensity, the occlusion height map
  from above, splashes and ripple decals.
- Tests: intensity 0 emits nothing and 1 emits the effect's rate; no
  particle lives below a roof; the emitter follows the camera.

### WE.4 Wet and snowy surfaces

- `wetness` and `snowCover` in `standard.glsl` with puddle and snow masks.
- Tests (on OpenGL): a wet surface is darker and shinier than a dry one; a
  surface facing down gets no snow; `wetness` 0 leaves the picture
  unchanged.

### WE.5 Documents

This file (marks [done]), materials (sky bodies, wet surfaces), particles
(rain and snow), the guide "A day with rain", README.
