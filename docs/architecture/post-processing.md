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
  volumetric fog -> depth prepass (+ motion vectors) -> ambient occlusion
    -> opaque -> sky -> transparent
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
  sampling the depth target in a pass; a depth prepass of each view
  (`DepthPrepass`): the opaque items draw their depth before the main
  pass, which then draws them with depth test `LessEqual` and no depth
  write, so each visible pixel is shaded once, and the ambient occlusion is
  computed from that depth before them. All variants of a surface shader
  place a vertex at the same depth (`invariant gl_Position`); a variant the
  backend did not build is replaced by the Error material's, so no item is
  left without depth. Motion vectors are written by the same prepass when
  the frame needs them (TAA or motion blur): an `Rg16Float` target and the
  `YQLORA_VELOCITY` variant of each material's own shader, so alpha tests
  and skins work; it takes the current and previous world matrix of each
  item, the previous bones of skins and the previous view projection, all
  without jitter; where nothing is drawn (the sky) the target keeps
  `kNoVelocity` and TAA reprojects by depth and the camera. Without motion
  vectors the prepass uses the depth variant (`YQLORA_DEPTH`) and has no
  colour target; a jitter of
  the projection for TAA (Halton 2, 3, eight phases; passes of a view's
  owner, drawn over the finished frame, get the view without it); history textures that live between frames of
  the same view (a persistent texture imported into each frame's
  `RenderGraph`); a mip chain made by a pass (downsampling for bloom and
  exposure); 3D textures for the grading LUT. Extract stays without
  memory: the previous matrices are kept by the renderer, per view, by
  node id and submesh (`MotionHistory`). `Transform3D::markTeleported`
  and `teleport` (set the pose and mark the jump; `RigidBody::teleport`
  and a cut of `CameraDirector` use it) make the node's items, and its
  children's, get no motion that frame, so a jump leaves no smear; a
  jump of the camera starts the TAA history anew.
- **Auto exposure without compute shaders.** The log luminance of the HDR
  picture is reduced by a chain of downsampling passes to one texel; the
  adapted value moves toward it at `speedUp` or `speedDown` and is kept in
  a 1 x 1 history texture. Shaders take the exposure from that texture
  through `exposure()` of `uniforms.glsl`, for manual exposure too (its
  value is written there), so there is one path and no branch. The frame
  is drawn with the exposure of the previous frame: one frame late,
  invisible at adaptation speeds. A history keeps two textures that swap
  roles each frame (read last frame's, write this frame's), since a pass
  may not read the texture it draws into; the speeds are in EV per second
  of real time (`FrameData::deltaTime`), 0 means at once. The first frame
  of a view starts from the camera's manual exposure within the limits.
  The record `AutoExposure` is on by default and then replaces the
  camera's manual EV; it has `minEv`, `maxEv`, `compensation` and a
  metering mask (centre weighted by default). A
  histogram with compute shaders comes later behind the same settings.
- **Colour grading is a LUT.** White balance, lift, gamma, gain,
  contrast, saturation, hue shift, curves and an optional `.cube` LUT file
  are baked into one 3D LUT (32 cells) when the settings or the file
  change, applied in the output pass after tone mapping. Changing ten
  grading values costs the same as one. The bake runs on the CPU
  (`gradeColor`, `GradingLutTexture`), so there is one formula and no
  render into a 3D target: white balance (in LMS, as Unity computes it),
  post exposure, contrast, lift, gamma, gain, hue and saturation in linear
  light, the curve and the `.cube` table on the sRGB encoded picture, as
  grading tools make them. The table is a resource of its own
  (`ColorLutData`, kind `colorLut`, `LUT_3D_SIZE`, `DOMAIN_MIN`,
  `DOMAIN_MAX`); a curve without keys leaves the picture as it is.
- **A game's own effects are materials.** A post shader is a `.yshader`
  with `#include <yqlora/post.glsl>`: it gets the colour of the previous
  pass, the depth, the motion vectors, the UV and the screen size, and
  writes a colour. A `PostProcessEffect` in a stack holds a material of
  such a shader, its point (`BeforeToneMap`, `AfterToneMap`), its order and
  its `intensity`: the result is mixed with the picture before it by
  `intensity`, which blends in volumes like any number. The material's own
  parameters do not blend: they are changed from code. An outline, a
  pixelated look, a heat haze, a scanner pulse: no engine code.
  `post.glsl` gives the vertex stage and `postUv()`, `postInput(uv)`,
  `postDepthAt(uv)`, `postMotion(uv)`, `post.screenSize` and
  `postOutput(color)`, which does the mix by `intensity`; its inputs take
  view set slots 9 to 12, so the material set stays the shader's own.
  Own effects of all layers of the stack are taken without override
  flags: one per material, its intensity blended by the layers' weights,
  its point and order from the layer that weighs more than half. An
  effect at intensity 0 is not drawn.
- **Editor and game the same.** The scene view uses the post-processing
  of the main camera, with the volumes taken where the editor camera is
  (a button of the view, on by default); the game view and a built
  game use their camera's.

## The effects

- **`AutoExposure`**: above.
- **`Bloom`**: the glare of bright light in the eye and the lens. By
  default physical: no threshold, a small share of the energy of every
  pixel (`intensity`, 0.04 by default) is spread over a wide, soft kernel
  (`scatter`, 0.85 by default: the glare of the sun spills over the edge
  that hides it), so only what is far brighter than white visibly glows: the
  sun turns into a blinding glow without a visible disc, a lamp has a soft
  halo, a white wall has none. The energy is kept (the spread share is
  taken from the pixel), so the exposure does not change. An optional
  `threshold` with a soft knee (off by default) gives the stylised kind;
  tint (dirt on the lens is `LensDirt`). A progressive downsample and
  upsample with a 13-tap filter (no flicker on small bright points). The
  bloom texture is mixed in by the output pass before tone mapping, so it
  costs no extra pass over the frame.
- **`LensFlare`**: ghosts and a halo of bright sources along the line
  through the centre of the frame, as a camera lens makes them: a look,
  not what an eye sees, so it is off by default; intensity, count and
  spacing of the ghosts, halo width and its share of the brightness,
  chromatic shift, a brightness
  threshold, a starburst texture (a built-in one by default, turning with
  the camera). Chapman's pseudo lens flare: the frame at half size is
  mirrored through the centre and what is above the threshold is gathered
  at the ghosts and on the halo ring, then softened by one more
  downsample. A ghost takes a small share of the light of its source, as
  the glass of a lens reflects a fraction of a percent, and the brightness
  above the threshold is compressed from above, so the sun gives a visible
  flare that is not a white blot and fires and lamps give almost none. A
  ghost is the frame shrunk towards the centre, so the source in it is
  magnified; its light is divided by the square of the magnification (it
  spreads over a larger area), otherwise a ghost with a scale near zero
  would blow a source in the centre up into a disc over the whole frame.
  The halo drifts apart in colour four times less than the ghosts.
  Flares of the sun are the same effect: the sun in the frame is the
  brightest source.
- **`LensDirt`**: dirt on the lens - a texture of smudges and streaks seen
  only where bright light comes through the lens: bloom and flares light
  it up (the sun from behind, headlights). Intensity and texture (a
  built-in procedural one by default, so it works at once); without a
  texture or at intensity 0 there is none. Off by default. The output pass
  multiplies all the light of the lens (bloom, flares, shafts) by it;
  Extract finds the textures (`FrameData::postProcessTextures`), the
  renderer does not read the resource cache.
- **`LightShafts`**: screen-space light shafts - rays from the sun (or from
  the bright sky behind the edges of objects), cut by objects through the
  depth of the frame: a radial blur from the sun's point on the screen over
  a mask of the sky (Mitchell, GPU Gems 3). Intensity, ray length, decay,
  a tint over the sky's colour, sample count, a switch; a sun behind the
  camera gives no shafts, and they fade as the sun leaves the frame. Off
  by default: it is a look. Shafts in `VolumetricFog` below are real light
  in the air, from every light; these are cheaper and need no fog.
- **`Antialiasing`**: `None`, `FXAA` (cheap, after tone mapping), `TAA`
  (jitter, reprojection by motion vectors at the nearest depth of the
  neighbourhood, the history clipped to the variance of the neighbours in
  YCoCg, read with Catmull-Rom, blended weighted by luminance so bright
  points do not flicker, a sharpening amount; the history keeps the log
  of the frame's exposure in its alpha and is rescaled when the exposure
  changes). TAA is the default; an MSAA target is not used with
  post-processing.
- **`DepthOfField`**: focus distance (or a focus node, whose distance is
  taken each frame), aperture (f-number) and focal length (from the
  camera's vertical field of view and `sensorHeight`, 24 mm of a full
  frame by default), so the circle of confusion is that of a real lens,
  f^2 / (N (S1 - f)) * (S2 - S1) / S2; near and far blur separately, a
  limit of the radius. Three passes: the circle of confusion at half size,
  a gather on a golden angle spiral whose samples count where their own
  circle reaches (Gustafsson's single pass bokeh; the background is not
  smeared over a sharp foreground, the blades shape the bokeh), and a
  composite with the sharp frame that lets a blurred foreground spill over.
  Off by default.
- **`MotionBlur`**: a shutter angle (180 degrees by default, 0 no smear),
  sample count, the camera's share and the objects' share separately, a
  limit of the length. McGuire's reconstruction filter: the longest smear
  per 16 x 16 tile and among its neighbours, then a gather along it in
  which nearer things cover farther ones (soft depth comparison), so a
  still background stays sharp and a moving object's smear goes over it.
  Uses the motion vectors, which then exist without TAA too.
- **`ColorGrading`**: above.
- **`Vignette`** (intensity, smoothness, roundness, colour),
  **`FilmGrain`** (intensity, grain size, less grain in bright parts by
  `response`, new each frame), **`ChromaticAberration`** (intensity: red
  and blue sampled at slightly different distances from the centre),
  **`LensDistortion`** (barrel above 0, pincushion below, a zoom): one
  pass over the tone mapped picture (`LookPass`), added only when one of
  them is on; at intensity 0 each leaves the picture as it was.
- **Stylised effects**, off by default. **`Outline`**: lines where the
  depth of the frame steps behind an edge and where the surface bends
  sharply, by normals reconstructed from depth (on each side the
  neighbour nearer in depth is taken, so an edge does not take the
  background). An edge is a neighbour farther away and off the plane of
  the point by more than `depthThreshold` of the distance to the camera,
  so a flat wall at any angle gets no lines; a crease is a neighbour on
  the same surface whose normal turns by more than `normalThreshold`
  degrees. The line lies on the near surface and a crease on one side, so
  `width` (pixels) is the same everywhere; colour, intensity, and a fade
  between `fadeStart` and `fadeEnd` metres. It is drawn over the HDR frame
  before anti-aliasing (`OutlineEffectPass`, `post/outline.frag`), so TAA
  smooths it with the frame and its colour goes through tone mapping like
  the scene (black stays black). **`Posterize`**: each channel of the
  finished picture keeps `bands` values, even to the eye (`Display`, in
  sRGB) or even in light (`LinearLight`), mixed in by `intensity`.
  **`Pixelate`**: the picture of `size` x `size` squares of frame pixels,
  each taking everything (colour, vignette, grain) from one pixel near its
  middle, without blur. Both are in the `LookPass`, pixels first, the
  bands after the vignette and before the grain. With them comes the
  built-in surface shader **`Toon`** beside `Standard` (`toon.yshader`,
  lighting in `toon.glsl`): the light of each source together with its
  shadow in `bands` levels counting the unlit one (0 only where there is
  no light at all, so the shadow edge stays in place), `bandSoftness` of
  the steps, the sky light flat (its average over all directions, the
  zeroth harmonic, darkened by occlusion), a rim light along the edge of
  the silhouette as bright as a white surface under the same light by
  `rimIntensity`. The same physical units as `Standard`, so a toon
  material sits in any lighting. `lighting.glsl` gives a shader its parts
  for that: `directionalLightAt`/`punctualLightAt` (direction, illuminance
  and shadow apart), `finishShading` (emission, haze, fog, exposure) and
  the variants without colour (`YQLORA_SHADES_COLOR`, `uncoloredResult`)
  and the fade of levels of detail (`discardLodFade`).
  A cartoon look is `Toon` materials, `Outline` and grading; a realistic
  one is the defaults.
- **`VolumetricFog`**: light scattered by the air itself, so shafts of
  the sun through trees and windows, the cone of a torch or a headlight
  and a glow around lamps are seen, and their shadows cut them. A grid of
  cells along the view frustum (froxels, 3D textures, slices growing with
  distance): each cell gets the density of the air (global, thinning with
  height, plus `FogVolume` components: a shape as zones have, their own
  density and colour, billows of procedural noise carried by their own wind
  velocity; a fog switched on with density 0 is thickened by the volumes
  alone), and the light that reaches it from the sun (through
  its shadow cascades), point and spot lights (through the shadow atlas)
  and the sky (ambient harmonics), with an anisotropic phase function
  (forward scattering: the fog glows towards the sun). Then the cells are
  integrated along each view ray into scattered light and transmittance,
  and every pixel (opaque, transparent and the sky) is fogged by the cell
  at its depth, so nothing is drawn twice. Jitter of the cells and
  reprojection of the previous frame (history textures) remove banding.
  Fields: density, albedo (colour), anisotropy, height of the base and
  height falloff, distance it covers, the share of the sky light, the
  number of slices; a light has its own `volumetric` multiplier (0 - it
  does not light the fog). By default it is on with a thin haze, as real
  air; it is turned off or made thick like any effect. The aerial
  perspective of the atmosphere stays for distances beyond the fog grid.
  No compute shaders: slices are drawn by fragment passes, like the
  atmosphere tables. Built in `VolumetricFogPass`: a cell covers 8 x 8
  pixels of the frame, the depth of a slice grows as the square of its
  number (`fog_grid.glsl`, dense near the camera), the grid is an
  `Rgba16Float` volume drawn a slice per pass. `post/fog_inject.frag`
  gives each cell its density and the light it scatters towards the
  camera: the sun through the atmosphere with one comparison in its shadow
  cascade (`sunShadowInAir`, no penumbra: the fog is soft anyway), the
  other directional lights, the sky light as the mean of its harmonics,
  point and spot lights with one comparison in their tile of the shadow
  atlas (`punctualShadowInAir`), each light times its `volumetric`
  multiplier, all with the Henyey-Greenstein phase. The density of a cell
  adds the `FogVolume`s of the frame (up to 16, `FogVolumeData`, collected
  by `PostProcessSystem`): their weight by the shape and blend distance as
  `zoneWeight`, times two octaves of value noise moved by the wind; the
  albedo is their mean by density. With TAA the place of the cell in
  its slice moves over the jitter cycle and the cell of the previous frame
  (the view's history volume, reprojected) is mixed in at 0.9.
  `post/fog_integrate.frag` sums the cells along the ray up to each slice
  with the energy conserving step of Hillaire (Frostbite, 2015): a cell
  adds S (1 - exp(-sigma d)) / sigma. `fog.glsl` gives `shade()`,
  `shadeUnlit()` and the sky the scattered light and the transmittance at
  a depth (the sky takes the end of the grid). Defaults: density 0.002 per
  metre, albedo 0.9, anisotropy 0.6, height falloff 0.05 per metre,
  96 metres, 64 slices.
- **`AmbientOcclusion`**: ambient light and reflections of the sky are
  dimmed in creases, corners, gaps and where objects touch the ground, so
  objects sit in the world instead of floating. GTAO (ground truth ambient
  occlusion, Jimenez 2016, laid out as XeGTAO) in `AmbientOcclusionPass`:
  after the depth prepass of a view, horizons are searched in the depth
  along a few directions per pixel (`post/gtao.frag`), with normals
  reconstructed from the depth (on each axis the neighbour nearest in
  depth, so an edge does not take the background); the cosine weighted
  visibility of the sky and a bent normal (the mean open direction) come
  out with noise that changes over the TAA jitter cycle. A depth aware 5 x 5
  blur (`post/gtao_denoise.frag`) removes the noise and brings a half
  resolution result up to the frame; TAA averages the rest. The texel
  (`occlusion.glsl`, `Rgba16Float`) holds the visibility, the bent normal in
  the world (octahedral) and the distance to the camera of the surface it
  is for. `shade()` takes it only for that surface, so transparent
  surfaces and particles, which are not in the depth, keep their sky
  light. There it dims ambient light and reflections, multiplied with
  the occlusion of the material's map, never direct light: the diffuse part
  with the multi-bounce of Jimenez (a light surface in a crease darkens
  less), reflections by specular occlusion of Lagarde (a smooth surface's
  narrow lobe darkens less), and the sky light is taken along the bent
  normal (its turn from the face normal is added to the surface normal, so
  normal maps stay). Fields: `intensity` (the power of the visibility: 1 as
  it is, 0 none), `radius` in metres, `falloff` (the share of the radius
  over which it fades out), `directions` and `steps` (quality),
  `halfResolution`, `enabled`. On by default; at intensity 0 its passes
  are not added.
- **Clouds**: a part of the sky, designed in
  [materials](materials.md#sky-shaders-done); they come in
  PP.8 with their own records in the `Physical` sky material.
- **`GlobalIllumination`**: light that bounces: a sunlit red wall tints
  the floor beside it, a room lit through a window is bright in its depth,
  a cave entrance glows inside. Live, so it follows the time of day, moving
  objects and lights switched by the game; baked lighting
  ([materials](materials.md#baked-lighting-planned)) stays for the
  cheapest static scenes and blends with it. Two parts, no compute
  shaders and no ray tracing hardware:
  - **an irradiance probe grid** [done] (`GiVolume`, a box along the
    world axes with a spacing; the volume that holds the camera, else the
    first one): each probe renders a small cube of the scene around it
    (`GiPass`: the six faces side by side in one target, 32 x 32 each, by
    one pass of the opaque items without a prepass - they write depth
    themselves, on a small face overdraw is cheaper than drawing the scene
    twice - lit by the
    sun, the lights, the sky light and, with `multipleBounces`, the
    previous state of the grid, so bounces add up over frames; exposure 1,
    so it keeps nits) and `post/gi_integrate.frag` folds the cube into the
    probe's tiles of two atlases in octahedral layout: irradiance (8 x 8,
    the cosine weighted sum over 256 Fibonacci directions, the luminance of
    a white diffuse surface like `ambientLight()`) and distances to the
    walls (16 x 16, mean and mean square); where nothing was drawn the sky
    light is taken. A few probes are updated per frame (`probesPerFrame`):
    never captured first, then the oldest, near the camera before far;
    once every probe is captured, only as many as make a round over all
    of them take `refreshSeconds` (4 by default; 0 - `probesPerFrame`
    every frame), so a settled volume costs little and still follows the
    time of day. A capture sees the volume and 30 m around it, skips
    submeshes smaller than 2 pixels on its 32-pixel face and draws meshes
    at their coarsest level of detail.
    Surfaces take the light of the eight probes around them (`gi.glsl`,
    as DDGI: trilinear weights, the side of the surface, Chebyshev
    visibility from the distances), so light does not leak through walls;
    a probe not captured yet does not count. This gives the light from
    what is off the screen. The atlases live between frames per volume
    node; the grid acts half a step beyond its outer probes (so the
    walls of a room whose probes stand inside it are covered) and fades
    to the sky light over the next half step. A
    probe capture picks the sun cascade by the camera the cascades were
    built for (`ShadowUniforms::cameraPosition`);
  - **screen-space GI** [done] over it (`ScreenGiPass`): at half the
    resolution four rays per pixel go over the hemisphere of its normal
    (cosine weighted, normal from the depth) in twelve steps up to
    `screenRadius` metres against the depth of the frame; a ray that hits
    takes the light of the previous frame of the view at the hit point
    (moved to the previous frame by the camera; a copy of the view's HDR
    target after its main pass, without exposure). If something else was
    there in the previous frame (the distance to the previous camera kept
    by `post/surface_distance.frag` differs by more than 5 percent: a
    character moved off and opened the wall), the ray counts as a miss.
    `post/ssgi_denoise.frag` blurs it 5 x 5 over the same surface, brings
    it up to the frame and mixes it with the previous frames clamped to
    this frame's neighbours, with the same check of the previous surface.
    `shade()` takes the light of the rays that hit plus the light of the
    grid (or the sky) for the share that missed, only for the surface the
    texel is for (`post/surface_distance.frag` keeps the distance to it),
    so transparent surfaces and particles keep the grid. This is the near
    detail the grid is too coarse for.
  It replaces the sky's ambient light in `shade()` where a volume covers
  the point (outside the sky light stays) and goes into the reflections
  as the light of rough metals (by roughness). Fields of `GiVolume`:
  `size`, `spacing`, `intensity` (0 is off), `probesPerFrame`,
  `refreshSeconds`, `multipleBounces`, `screenIntensity` (0 is off), `screenRadius`.
  On where a `GiVolume` is; without it the scene lights as before.
- Screen-space reflections belong to the lighting part of the
  photorealism stage, not here; they plug into the same stack of
  settings.

## From code

- `Camera3D::postProcess()` - the camera's settings, every record and
  field, read and set.
- `PostProcessVolume`: `weight`, `priority`, shape, records; a game fades
  an effect by animating `weight`.
- `FogVolume`: shape, `density`, `albedo`, `noiseScale`, `noiseStrength`,
  `wind`; `Light3D::volumetric`.
- `scene.system<PostProcessSystem>()->settingsAt(camera)` - the blended settings this
  frame (for a game's own effect that reads them).
- A custom effect's material is changed like any material
  ([materials from scripts](materials.md#materials-from-scripts-done)).

## Editor

- The inspector of a camera and of a volume shows the effects as folds,
  each field with its override checkbox; own effects are a plain list,
  always taken. Ticking a field starts it from the value below
  (`PostProcessSettings::overrideFrom`): under a camera the project
  settings, under a volume also the main camera
  (`editor::postProcessBelow`), so the picture does not jump. Editing a
  field without the tick ticks it; a field without it is drawn pale.
- A volume's gizmo (`VolumeGizmo`): the shape of a post-processing or a
  fog volume with its blend edge as a second, fainter outline (the zone
  lines of reverb and ambience zones are the same, `zoneShapeLines`), the
  box of a GI volume along the world axes.
- "Create > Volume" in the scene tree: a post-processing, a fog or a GI
  volume as a node named by its type, where the scene view looks;
  "Create > Post Effect" in Files (a template with `post.glsl`).
- The scene view has a button that turns post-processing off there
  (`EditorSettings::viewportPostProcess`): the frame with the camera's
  exposure and no effects.

## Where the engine ends and the game begins

The engine gives the effects, the stack of settings with volumes and
blending, and the way to add a game's own effect as a material. Which
look a game has, when an effect fades in (a hit, a low health, a dream)
and the game's own effects are the game.

## Phases (a commit per phase)

### PP.1 The stack and the frame's needs [done]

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

### PP.2 Auto exposure and bloom [done]

- The luminance chain, adaptation, the exposure read from the texture,
  `Auto` exposure mode; bloom.
- Tests: a scene twice as bright settles to an exposure half as large
  within `minEV` and `maxEV`; adaptation takes the time its speed gives;
  `compensation` of +1 doubles the exposure; physical bloom keeps the
  energy of the frame and a pixel 1000 times brighter than white glows
  around while a white one stays almost unchanged; with a threshold a
  pixel below it does not spread; turning an effect off removes its pass
  from the graph.

### PP.3 Motion vectors and anti-aliasing [done]

- The velocity target, previous matrices in the renderer, the teleport
  mark, projection jitter, TAA, FXAA.
- Tests: a static scene with a moving camera gives motion vectors that
  match the camera's motion; a moving object's vectors match its motion;
  a teleported node gives no vector (no smear after a cut); TAA of a still
  scene converges to the average of the jittered frames.

### PP.4 Depth of field, motion blur and the look [done]

Three commits: PP.4a depth of field and motion blur [done], PP.4b
vignette, grain, chromatic aberration and lens distortion [done], PP.4c lens
flare, lens dirt and light shafts [done].

- Depth of field, motion blur, vignette, grain, chromatic aberration,
  lens distortion, lens flare, lens dirt, light shafts.
- Tests: a point at the focus distance stays sharp and one far from it is
  blurred by the circle of confusion of the lens; motion blur with a
  closed shutter changes nothing, an open one smears a moving object; each look effect at intensity 0 changes
  nothing (compared to the pass turned off); a lens flare of a bright
  point lies on the line through the centre of the frame and moves with
  the point; lens dirt shows around a bright point and not on a dark
  frame; shafts go from the sun's point on the screen, an object between
  the camera and the sun leaves a dark streak behind it, and a sun behind
  the camera gives no shafts.

### PP.5 Colour grading and custom effects [done]

- 3D textures in the RHI, the LUT bake, `.cube` loading, `post.glsl`,
  `PostProcessEffect`, the "Post effect" shader template.
- Tests: a neutral grading gives an identity LUT; saturation 0 gives grey;
  a `.cube` file loads and applies; a custom effect that inverts colours
  runs at its point and in its order; its `intensity` blends in a
  volume and at 0 the pass is skipped.

### PP.6 Ambient occlusion [done]

- The depth prepass of the opaque items (with motion vectors when the frame
  needs them; the main pass then draws with depth test `LessEqual` without
  writing, no overdraw), GTAO at full or half resolution, the blur,
  occlusion in `shade()`; 32 textures per shader in the profile.
- Tests: a plane in the open stays unoccluded; the inner corner of two
  walls is darker than the middle of a wall by ambient light, and not
  darker by a direct light alone; a box on a plane darkens the plane near
  its base and not a radius away; intensity 0 and the switch off give the
  picture without occlusion; the occlusion does not depend on the
  distance of the camera to the corner.

### PP.7 Volumetric fog [done]

Two commits: PP.7a the grid, the sun and the sky [done], PP.7b
`FogVolume` and the lights [done].

- 3D render targets (a slice per pass), the density and lighting of the
  cells, integration, fogging in `shade()` and the sky, jitter and
  reprojection, `FogVolume`, point and spot lights in the fog, the
  `volumetric` multiplier of lights [done].
- Tests: an object at distance x behind a fog of density d keeps
  exp(-d x) of its light; fog lit by the sun in front of a black wall
  glows, unlit fog does not; a box between the camera and the sun leaves a
  darker shaft behind it; the cone of a spot light is seen in the fog and
  a caster cuts it; fog thins with height by its falloff; a `FogVolume`
  thickens the fog only inside its shape; a light with `volumetric` 0
  does not light the fog; fog turned off removes its passes.

### PP.8 Clouds [done]

Two commits: PP.8a clouds in the sky [done], PP.8b cloud shadows on the
ground and in the fog, clouds in the sky light [done].

- Volumetric clouds of the `Physical` sky
  ([materials](materials.md#sky-shaders-done)): 3D noise
  textures, the march at low resolution with reprojection, lighting by the
  sun through the atmosphere and the sky, cloud shadows on the ground and
  in the fog, the sky capture at a limited rate with wind.
- Tests: coverage 0 gives the sky without clouds, coverage 1 hides the
  sun disc; at sunset the cloud side facing the sun is redder than the
  far side; clouds move with the wind by its speed and direction; a cloud
  between the sun and a plane shades the plane; with the switch off the
  sky is the same as before.

### PP.9 Global illumination [done]

Two commits: PP.9a the probe grid [done], PP.9b screen-space GI [done].

- `GiVolume`, probe capture into small cubes with the lights and the
  previous bounce, harmonics and distances per probe, the update budget,
  sampling with visibility in `shade()`, screen-space GI with temporal
  and spatial denoising, blending with the sky light outside volumes.
- Tests: a white floor beside a sunlit red wall is redder than without
  GI; a room with a window gets brighter inside with GI than with the sky
  light alone, and its far corner stays darker than the window side; a
  thin wall does not let the light of the sunlit side leak to the dark
  side; a second bounce adds light (bounce count 2 is brighter than 1,
  and the sum converges); moving the sun changes the probes within the
  update budget's frames; with the switch off the picture is as before.

### PP.10 Stylised looks [done]

- `Outline`, `Posterize`, `Pixelate`, the `Toon` surface shader.
- Tests: an outline is drawn on a depth step and not on a flat wall
  facing the camera; `Posterize` with 4 bands gives no more than 4 values
  per channel; `Pixelate` with size 8 gives blocks of 8 x 8 equal pixels;
  `Toon` with 3 bands lights a sphere with no more than 3 levels of
  brightness from one light.

### PP.11 Editor and documents [done]

- Inspectors with override checkboxes, the volume gizmo, post-processing
  in the scene view, "Create" items; a "Post-processing" guide, this
  file - [done].
- Tests (logic without the interface): turning an override on copies the
  current value as the starting one; the scene view uses the main
  camera's stack.
