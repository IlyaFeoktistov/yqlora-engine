# Graphics settings

[Русская версия](graphics-settings.ru.md)

What the player chooses about the picture in a settings menu, on top of
the project's `Graphics` section: anisotropic filtering, anti-aliasing,
quality presets, the effects one by one, texture quality, view distance,
frame rate, field of view and brightness.

Status marks: see [README](README.md).

## Decisions [planned]

- **One place for the player's choices**: `GraphicsChoice` (now shadows,
  shadow quality, render scale and sharpness, [UI.10](ui.md)) gets every
  new setting; the project's `Graphics` section gives the defaults, the
  player's choice overrides them and is kept in `settings.json`. A
  feature added later (an effect of post-processing, reflections, hair)
  adds its choice here, not a setting of its own somewhere else.
- **Settings are described, not listed by hand**: each choice is a
  registered property of `GraphicsChoice` with its name, range and
  translation, so the settings menu template builds its rows from the
  description and a new choice appears in every game's menu with no
  change of the template (a game can still lay out its own menu).
- **Presets**: `quality` `Low`, `Medium`, `High`, `Ultra`, `Custom`.
  A preset sets every choice at once from a table in the project's
  `Graphics` section (a game tunes what `Medium` means for it); changing
  one choice makes it `Custom`. `High` is the project as authored.
- **Applied at once**, in Play too, without a restart: samplers,
  targets and passes are rebuilt when `revision` changes; only the
  window mode and the resolution (already in `display()`) touch the
  window.

## Choices

- **Anisotropic filtering**: `Off`, `2x`, `4x`, `8x`, `16x` (`8x` by
  default): textures seen at a grazing angle (floors, roads, walls along
  the view) stay sharp instead of blurring. The texture samplers get the
  maximum anisotropy (OpenGL: `GL_EXT_texture_filter_anisotropic`, core
  since 4.6 and present on every desktop GPU; Vulkan: `samplerAnisotropy`),
  clamped to what the GPU reports. Samplers of the interface, of lookup
  tables and of render targets keep it off (`TextureSampling::anisotropy`
  is per sampler, the engine's own textures set it).
- **Anti-aliasing**: `Off`, `FXAA`, `TAA` (from
  [post-processing](post-processing.md) PP.3), with the TAA sharpness.
- **Effects** one by one: bloom, motion blur, depth of field, ambient
  occlusion, screen-space reflections when they come, volumetric light;
  off means the pass is not run at all.
- **Reflections**: probe resolution and update, planar reflections on or
  off and their resolution ([reflections](materials.md#reflections-planned)).
- **Texture quality**: `Full`, `Half`, `Quarter`: the largest mips are
  skipped on upload, so a weak GPU with little memory runs the game.
- **View distance / detail**: a multiplier of LOD distances and of the
  culling distance of small objects ([performance](performance.md)).
- **Frame rate limit**: off, 30, 60, 120, 144, or a number; with vsync
  off it saves power and heat on a laptop.
- **Field of view** for first and third person cameras (a game says
  which cameras follow it), in degrees, horizontal or vertical.
- **Brightness** (gamma of the output) with a calibration screen in the
  template: a sign that must be barely visible.
- **Hair quality** ([hair](hair.md)) once hair exists.
- **Ray tracing** effects one by one ([rendering](rendering.md#hardware-ray-tracing-planned-after-the-vulkan-backend))
  on a GPU that has it, once it comes.

## From code

`graphics()` of a script: every choice read and set, `preset(quality)`,
`reset()`, `revision()`; `GraphicsChoice::choices()` gives the described
list for a menu of a game's own.

## Where the engine ends and the game begins

The engine applies every choice, keeps it, describes it for menus and
gives presets. The game decides what its presets mean (the table in its
`Graphics` section), which choices its menu shows and how it looks.

## Phases (a commit per phase)

### GS.1 Anisotropic filtering

- `TextureSampling::anisotropy`, the GPU limit from the backend, the
  project default and the player's choice, rebuilt samplers on change.
- Tests: a sampler of a surface texture gets the chosen anisotropy and
  one of a render target gets none; on OpenGL a checker floor at a grazing
  angle keeps more contrast far away with `16x` than with `Off`; the value
  is clamped to the GPU limit.

### GS.2 Described choices, presets and the menu

- Choices as registered properties, the preset table in `Graphics`,
  `Custom`, the menu template building its rows from the description;
  anti-aliasing, effects, frame rate limit, field of view, brightness
  with the calibration screen, texture quality, view distance.
- Tests: a preset sets every choice from the table; a changed choice
  makes `Custom`; the template shows a choice added to `GraphicsChoice`
  with no change of its own; `Quarter` textures upload two mips fewer;
  the frame limit holds the frame time; the choices survive a restart.

### GS.3 Documents

This file (marks [done]), ui (the menu), the guide "Settings menu", README.
