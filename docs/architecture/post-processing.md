# Post-processing

[Русская версия](post-processing.ru.md)

Effects over the rendered picture of a camera: auto exposure, bloom,
anti-aliasing, depth of field, motion blur, colour grading, vignette and
grain, and a game's own effects; changed smoothly by zones in the scene.
This is the post-processing part of
[photorealism by default](rendering.md#photorealism-by-default-planned-after-the-mvp);
it comes in the MVP, after audio and animation, and the rest of that stage
after the MVP.
Realistic is only the default: every effect has its parameters and its
switch, and the stylised effects below give a cartoon or pixel look with no
code of a game.

## Decisions [planned]

- **Each effect is its own record and its own pass.** An effect is a
  record of settings (`Bloom`, `AutoExposure`, `DepthOfField`, ...) with
  an `enabled` switch, and a render graph pass that reads them. A new
  effect is a new record and a new pass, and one line in the list of
  effects; nothing else changes. Every effect can be turned off and has
  all its parameters exposed; realistic values are only the defaults.
- **Settings come from a stack.** The settings of a camera's frame are
  computed each frame: the project defaults (Graphics), then the camera's
  own `PostProcessSettings`, then the volumes that cover the camera by
  priority, each blended by its weight. A field of a record is overridden
  only when its override flag is set, so a volume that changes only the
  bloom intensity touches nothing else. Blending is done on records by the
  registry (numbers and colours linearly, switches and enums at half of the
  weight): the same code for every effect, no per-effect blending.
- **Volumes are components.** `PostProcessVolume` on a `Node3D`: a shape
  (`Global`, `Box`, `Sphere`), `blendDistance` (the camera fades the volume
  in over that distance outside the shape), `weight`, `priority`, and the
  overridden records. A cave darker and bluer, underwater blur and colour,
  a drug effect by `weight` from code.
- **Where they run.** In the render graph of a view:
  ```
  opaque (+ motion vectors) -> sky -> transparent
    -> [HDR, linear] the luminance measure of auto exposure, TAA,
       depth of field, motion blur, bloom, custom "BeforeToneMap"
    -> output: tone mapping, colour grading LUT, sRGB
    -> [LDR] FXAA, vignette, grain, chromatic aberration, lens
       distortion, custom "AfterToneMap"
    -> HUD, editor passes
  ```
  Effects in HDR work in linear light; the ones after are a look on the
  final picture.
- **What the frame needs**, added to the renderer once for all effects:
  sampling the depth target in a pass; motion vectors (an `Rg16Float`
  target written by the opaque pass from the current and the previous
  world matrix of each item and the previous view projection); a jitter
  of the projection for TAA; history textures that live between frames of
  the same view (a persistent texture imported into each frame's
  `RenderGraph`); a mip chain made by a pass (downsampling for bloom and
  exposure); 3D textures for the grading LUT. Extract stays without
  memory: the previous matrices are kept by the renderer, per view, by
  node id and submesh. `Transform3D::teleport` (a new call: set the pose
  and mark the jump; the teleports of physics and rigs use it) makes the
  node's items get no motion that frame, so a cut leaves no smear.
- **Auto exposure without compute shaders.** The log luminance of the HDR
  picture is reduced by a chain of downsampling passes to one texel; the
  adapted value moves toward it at `speedUp` or `speedDown` and is kept in
  a 1 x 1 history texture. Shaders take the exposure from that texture
  through `exposure()` of `uniforms.glsl`, for manual exposure too (its
  value is written there), so there is one path and no branch. The frame
  is drawn with the exposure of the previous frame: one frame late,
  invisible at adaptation speeds. It is one more mode of the camera's
  exposure (`Auto` beside the manual EV), with `minEV`, `maxEV`,
  `compensation` and a metering mask (centre weighted by default). A
  histogram with compute shaders comes later behind the same settings.
- **Colour grading is a LUT.** White balance, lift, gamma, gain,
  contrast, saturation, hue shift, curves and an optional `.cube` LUT file
  are baked into one 3D LUT (32 cells) when the settings change, applied in
  the output pass after tone mapping. Changing ten grading values costs
  the same as one.
- **A game's own effects are materials.** A post shader is a `.yshader`
  with `#include <yqlora/post.glsl>`: it gets the colour of the previous
  pass, the depth, the motion vectors, the UV and the screen size, and
  writes a colour. A `PostProcessEffect` in a stack holds a material of
  such a shader, its point (`BeforeToneMap`, `AfterToneMap`), its order and
  its `intensity`: the result is mixed with the picture before it by
  `intensity`, which blends in volumes like any number. The material's own
  parameters do not blend: they are changed from code. An outline, a
  pixelated look, a heat haze, a scanner pulse: no engine code.
- **Editor and game the same.** The scene view uses the post-processing
  of the main camera, with the volumes taken where the editor camera is
  (a toggle in the view's menu, on by default); the game view and a built
  game use their camera's.

## The effects

- **`AutoExposure`**: above.
- **`Bloom`**: the glare of bright light in the eye and the lens. By
  default physical: no threshold, a small share of the energy of every
  pixel (`intensity`, 0.04 by default) is spread over a wide, soft kernel
  (`scatter`), so only what is far brighter than white visibly glows: the
  sun turns into a blinding glow without a visible disc, a lamp has a soft
  halo, a white wall has none. The energy is kept (the spread share is
  taken from the pixel), so the exposure does not change. An optional
  `threshold` with a soft knee (off by default) gives the stylised kind;
  tint, a dirt texture with its intensity. A progressive downsample and
  upsample with a 13-tap filter (no flicker on small bright points).
- **`LensFlare`**: ghosts and a halo of bright sources along the line
  through the centre of the frame, as a camera lens makes them: a look,
  not what an eye sees, so it is off by default; intensity, count and
  spacing of the ghosts, halo width, chromatic shift, a starburst texture.
- **`Antialiasing`**: `None`, `FXAA` (cheap, after tone mapping), `TAA`
  (jitter, reprojection by motion vectors, neighbourhood clamping, a
  sharpening amount). TAA is the default; an MSAA target is not used with
  post-processing.
- **`DepthOfField`**: focus distance (or a focus node), aperture (f-stop)
  and focal length (from the camera's field of view and its `sensorSize`,
  36 mm by default), so the blur follows a real lens; bokeh by a gather of
  a disc with a blade count; near and far blur separately.
- **`MotionBlur`**: intensity as a shutter angle, sample count, the
  camera's share and the objects' share separately.
- **`ColorGrading`**: above.
- **`Vignette`**, **`FilmGrain`**, **`ChromaticAberration`**, **`LensDistortion`**:
  intensity and their few shape fields.
- **Stylised effects**, off by default: **`Outline`** (edges by depth and
  by normals reconstructed from depth: colour, width in pixels, depth and
  normal thresholds, fading with distance), **`Posterize`** (colour bands:
  their count per channel, in linear light or after tone mapping),
  **`Pixelate`** (pixel size, the picture snapped to a coarse grid without
  blur). With them comes the built-in surface shader **`Toon`** beside
  `Standard`: lighting in bands (count, softness of the edges), a rim
  light, shadows of the lights in the same bands. A cartoon look is
  `Toon` materials, `Outline` and grading; a realistic one is the
  defaults.
- Ambient occlusion (SSAO), screen-space reflections and fog belong to
  the lighting part of the photorealism stage, not here; they plug into
  the same stack of settings.

## From code

- `Camera3D::postProcess()` - the camera's settings, every record and
  field, read and set.
- `PostProcessVolume`: `weight`, `priority`, shape, records; a game fades
  an effect by animating `weight`.
- `scene.postProcess().settingsAt(camera)` - the blended settings this
  frame (for a game's own effect that reads them).
- A custom effect's material is changed like any material
  ([materials from scripts](materials.md#materials-from-scripts-done)).

## Editor

- The inspector of a camera and of a volume shows the records as folds,
  each field with its override checkbox (in a volume) and the record with
  its `enabled`.
- A volume's gizmo is its shape and the blend distance as a second,
  fainter outline.
- "Create > Post-processing volume" and "Create > Shader > Post effect"
  (a template with `post.glsl`).

## Where the engine ends and the game begins

The engine gives the effects, the stack of settings with volumes and
blending, and the way to add a game's own effect as a material. Which
look a game has, when an effect fades in (a hit, a low health, a dream)
and the game's own effects are the game.

## Phases (a commit per phase)

### PP.1 The stack and the frame's needs

- Effect records with override flags, blending by the registry, the
  camera's settings, `PostProcessVolume`, the project defaults; depth
  sampling, persistent history textures, the downsample pass, `exposure()`
  from a texture.
- Tests: a field without its override flag keeps the value below it; two
  volumes blend by weight and priority; a camera outside a volume by half
  its `blendDistance` gets half its weight; switches change at half of the
  weight; the settings of a view without volumes equal the camera's; a
  history texture keeps its contents to the next frame of the same view;
  manual exposure through the texture draws the same picture as before.

### PP.2 Auto exposure and bloom

- The luminance chain, adaptation, the exposure read from the texture,
  `Auto` exposure mode; bloom.
- Tests: a scene twice as bright settles to an exposure half as large
  within `minEV` and `maxEV`; adaptation takes the time its speed gives;
  `compensation` of +1 doubles the exposure; physical bloom keeps the
  energy of the frame and a pixel 1000 times brighter than white glows
  around while a white one stays almost unchanged; with a threshold a
  pixel below it does not spread; turning an effect off removes its pass
  from the graph.

### PP.3 Motion vectors and anti-aliasing

- The velocity target, previous matrices in the renderer, the teleport
  mark, projection jitter, TAA, FXAA.
- Tests: a static scene with a moving camera gives motion vectors that
  match the camera's motion; a moving object's vectors match its motion;
  a teleported node gives no vector (no smear after a cut); TAA of a still
  scene converges to the average of the jittered frames.

### PP.4 Depth of field, motion blur and the look

- Depth of field, motion blur, vignette, grain, chromatic aberration,
  lens distortion, lens flare.
- Tests: a point at the focus distance stays sharp and one far from it is
  blurred by the circle of confusion of the lens; motion blur of zero
  intensity changes nothing; each look effect at intensity 0 changes
  nothing (compared to the pass turned off); a lens flare of a bright
  point lies on the line through the centre of the frame and moves with
  the point.

### PP.5 Colour grading and custom effects

- 3D textures in the RHI, the LUT bake, `.cube` loading, `post.glsl`,
  `PostProcessEffect`, the "Post effect" shader template.
- Tests: a neutral grading gives an identity LUT; saturation 0 gives grey;
  a `.cube` file loads and applies; a custom effect that inverts colours
  runs at its point and in its order; its `intensity` blends in a
  volume and at 0 the pass is skipped.

### PP.6 Stylised looks

- `Outline`, `Posterize`, `Pixelate`, the `Toon` surface shader.
- Tests: an outline is drawn on a depth step and not on a flat wall
  facing the camera; `Posterize` with 4 bands gives no more than 4 values
  per channel; `Pixelate` with size 8 gives blocks of 8 x 8 equal pixels;
  `Toon` with 3 bands lights a sphere with no more than 3 levels of
  brightness from one light.

### PP.7 Editor and documents

- Inspectors with override checkboxes, the volume gizmo, post-processing
  in the scene view, "Create" items; a "Post-processing" guide, this
  file - [done].
- Tests (logic without the interface): turning an override on copies the
  current value as the starting one; the scene view uses the main
  camera's stack.
