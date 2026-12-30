# Performance and debugging

[Русская версия](performance.ru.md)

Seeing what a frame costs and why, changing the engine and the game while
it runs, and the optimizations that make large scenes cheap: frame
statistics, the profiler, the console, levels of detail, instancing,
occlusion culling and texture streaming.

Status marks: see [README](README.md).

## Decisions [planned]

In the MVP, after particles (the instancing of particles is used here) and
before baked lighting. Measuring comes first: the statistics and the
profiler are the first phases, so every optimization after them is checked
by numbers, not by eye.

- **Frame statistics** (`FrameStats`, one per program in `EngineServices`,
  shared with the Play copy) **[done]**: each part fills its own fields of
  the current frame (`FrameSample`), `FrameLoop` ends the frame after
  `present` and keeps the last 300 frames for the graph. The frame loop
  gives the length of the frame and the CPU time of every stage; the RHI
  counts draw calls and triangles (in `CommandList` itself, for every
  backend); `prepareView` counts objects drawn and culled; the render
  graph measures every pass as a GPU zone (`beginGpuZone`, timestamps read
  when ready - usually two frames later - so the CPU never waits for the
  GPU); the scene gives its nodes and components, physics its bodies and
  the awake ones. What costs time - stage times, GPU zones, walking the
  scene, the history and the overlay - is collected only while the
  statistics are watched (`FrameStats::active`); the draw counters are a
  sum per draw call and always run. Memory of resources and of the GPU by
  kind comes with texture streaming (PE.7).
- **The overlay** **[done]** is drawn by the player interface renderer, not
  by ImGui, so it works the same in a built game, in Play and in the Game
  window: FPS (average of 60 frames), frame time, CPU without the wait in
  `present`, GPU, draw calls and triangles; in full - the time of every
  stage, objects, nodes, bodies, the most expensive GPU passes and a graph
  of the frames with lines at 60 and 30 FPS. Three levels (off, short,
  full) switched by the action `Statistics` (F3 by default); in the editor
  also by a button of the scene window. In a built game F3 works only if
  the project allows it (Debug section, `statisticsInBuiltGame`); the
  console variable `stats` comes with the console (PE.3).
- **The profiler**: zones in the engine and in scripts with one macro,
  `YQLORA_PROFILE_ZONE("name")` (public, so a game measures its own code)
  **[done]**. One profiler per program (`profiler()`, like the log: a
  zone stands anywhere in the code, where the services cannot be passed);
  while it is off a zone costs one read of a flag. Each thread writes its
  finished zones into its own ring of the last 65536 (name, start, end,
  nesting), the profiler keeps the last 300 frames (`FrameLoop` ends them);
  a name from data (a render pass, a system, a component type) is interned
  once. Zones stand in the frame stages, the scene step (fixed steps,
  update, late update, tree changes), every system and every component
  call by its type, the extract parts, every render graph pass, every
  editor window and worker pool task; threads are named ("Main", "Worker
  2"). The editor has a "Profiler" window, a tab next to Files that
  records only while it is on screen: a graph of frames to pick a slow one
  (a click stops recording), the timeline of its zones by thread with
  nesting in rows (Ctrl and the wheel zoom it), a table of zones by total
  and self time and the GPU passes from the frame statistics. A built game
  started with `--profile` sends the same data to the editor over a local
  socket. For a deep look the engine can be built with Tracy (BSD-3): the
  same macro then feeds Tracy too, and its own viewer opens the capture.
- **Console variables and commands**: a variable (`ConsoleVariable`: name,
  type, help, default, flags "saved" and "cheat") and a command
  (`ConsoleCommand`: name, help, arguments) are registered by the engine and
  by the game, like methods in the registry, so Luau gets them without
  extra work. Engine variables are thin views of existing settings
  (`r.shadows.quality` is the shadow quality of the Graphics section), not
  a second copy of them.
- **The console** opens with the action `Console` (the key under Escape by
  default) in a game and in Play: the log with filters by level and
  category, input with history and completion of names and values. The
  editor has the same as a panel next to the log; its commands go to the
  Play copy. In a built game the console is off unless the project allows
  it (Debug section), and "cheat" variables only work in a debug build.
- **Text on the screen from code**: `debugDraw().screenText(text,
  seconds, colour)`, the lines stack in a corner and fade; with a key the
  same line is replaced instead of added (a value that changes every
  frame).
- **Mesh optimization on import** **[done]** with meshoptimizer (MIT):
  every submesh and level gets its triangles ordered for the vertex cache
  and against overdraw, then the vertices are ordered for fetching (the
  bone stream with them) and unused ones dropped. The same triangles,
  drawn faster.
- **Levels of detail** **[done]**: `MeshData::lods` - simplified copies of
  the mesh on its own vertices, each with its own indices and submeshes by
  the slots of the full mesh, and `screenSize`: the level starts when the
  sphere around the bounds takes less than this share of the frame height.
  Physics, navigation and picking take only the full mesh; the GPU gets the
  indices of all levels in one buffer (`drawnIndices`, `levelRange`).
  - Made on import by simplification (`meshopt_simplifyWithAttributes`
    with normals). The import setting `lods` of a model is a list of levels:
    the share of triangles each keeps and its screen size; by default a
    half, a quarter and an eighth. Submeshes are simplified each on its own,
    and the points they share are locked, so no crack opens between them.
    A level that removes almost nothing ends the chain. An automatic
    screen size comes from the simplification error: the level starts when
    its error would be smaller than a pixel on a 1080p screen.
  - Or taken from the file: the mesh of a node `Name_LOD1`, `Name_LOD2` is
    a level of the mesh of `Name` (or `Name_LOD0`), its nodes leave the
    model tree; the screen size comes from the setting of that level or is
    half of the previous one. Such meshes are not simplified.
  - The level is chosen in Extract by the camera of the main view (in the
    editor - by the camera of the scene window) from the screen share times
    the Graphics setting `lodDistanceScale`, shifted by `MeshRenderer::
    lodBias`. Around each threshold (`kLodFadeBand`, 10 % of it both ways)
    both levels are drawn: one dissolves into the other by a screen noise
    (`discardLodFade`, the same threshold for both, so together they cover
    every pixel once and temporal anti-aliasing blends them). Shadows draw
    one level coarser with their own items (`DrawItem::shadowOnly`) when it
    differs from the level of the views.
  - A custom lighting function calls `discardLodFade()` at the start of its
    colour path, as `shade()` does; the variants without colour do it in
    `uncoloredResult`.
- **Impostors for far models**: the last level of detail is a flat
  picture of the model instead of its triangles. Baking is a step of the
  model's import, not a separate tool: the import setting "Impostor" of a
  model (off for ordinary models; putting a prefab into the instance brush
  of vegetation turns it on for its models, so every tree gets one without
  asking) makes the editor bake it in the background, again whenever the
  model or its materials change, and a built game takes it with the model.
  The baker renders the model
  from many sides - directions on an octahedron (Ryan Brucks, "Octahedral
  Impostors", 2018): over the hemisphere for what stands on the ground
  (trees, houses), over the whole sphere for what is seen from below too -
  into an atlas of frames (for example 12 x 12 frames): base colour with
  alpha, normal and depth, roughness and metallic. Far away
  `MeshRenderer` (and foliage instances) draws one quad facing the camera
  instead of the model and takes the frame of the side the camera looks
  at the model from: from the side - the side view, from above - the
  crown from above; the three nearest frames blend and the depth of a
  frame shifts the sample (parallax), so the change of frames is not
  seen. The picture is lit by the baked normals through the usual
  `shade()`, so light, shadows, the time of day, fog and GI are the same
  as on the model; the same quad with the same picture casts shadows. The
  change from the model to the impostor uses the same dithering as
  between levels; the distance is a share of the screen, as for levels,
  with a bias per renderer and in the Graphics section. An impostor is a
  `.yimpostor` resource next to the model (atlas and sizes), hidden in
  Files like the other import products.
- **Instancing** **[done]**: submeshes with the same mesh of the same
  revision, the same index range, material, overrides, layer and
  `receiveShadows` are drawn with one instanced draw (`batchDraws`, the
  `YQLORA_INSTANCED` shader variant, the same one vegetation uses) when a
  pass has at least two of them; no flag needed. The matrices of a group are
  instances in the frame buffer, one write per pass. The groups of a view
  are found once and shared by the prepass and the main pass: different
  position expressions in the shader would give different depth. While the
  frame writes motion vectors, only still submeshes join groups: an
  instance has no previous matrix. Shadows group solid casters by shape,
  without the material (they share one depth shader), alpha-tested ones
  like a view does. GI probe capture groups each face. Skinned submeshes,
  submeshes with their own instances and those in a level-of-detail fade
  band draw alone; transparent ones draw one by one, the blending order
  matters more.
- **Occlusion culling**: on the CPU, because OpenGL 3.3 has no compute
  shaders: the large static meshes (or their lowest level) are rasterized
  into a small depth buffer (Masked Software Occlusion Culling, Intel,
  Apache 2.0), and the bounds of the other objects are tested against it,
  on worker threads, before Prepare. Off per camera and in the Graphics
  section.
- **Texture streaming**: a texture is loaded with its small mips first,
  the large ones when an object that uses it is close enough on screen;
  a budget of GPU memory in the Graphics section drops the large mips of
  the textures used least recently. It uses the background loading of
  [building](build.md) (B.7).
- **Crash reports**: when a game, Play or the editor crashes (a signal on
  Linux, a structured exception on Windows, `std::terminate`, a failed
  engine assertion), a handler that allocates nothing writes a report
  folder: the stack of every thread with names and lines (cpptrace, MIT;
  the debug symbols of a build are kept next to it, or in a separate file
  of a release build), a minidump on Windows (`MiniDumpWriteDump`), the
  last 500 lines of the log, the engine and game versions, the OS, the GPU
  and driver, the graphics choice and the open scene. The next start shows
  "the game closed unexpectedly" with the folder; the editor also offers to
  restore the scenes it saved in the background (autosave of open scenes
  into the project's hidden folder every few minutes and before Play).
  Sending reports anywhere is the game's decision: the engine gives the
  folder and a hook `onCrashReport(path)` for the next start, nothing
  leaves the machine by default.

## Where the engine ends and the game begins

The engine measures, shows and optimizes the frame, and gives the console
and its variables. The game decides which of its own values and commands
it registers, what it measures with its own zones, and whether players get
the console in a released game.

## Phases (a commit per phase)

### PE.1 Frame statistics and the overlay [done]

- `FrameStats` with the counters above, CPU times of the frame stages, GPU
  times of the render passes by timer queries in the RHI, the overlay in
  the player interface renderer, the action `Statistics`.
- Tests: draw calls and triangles of a scene with three meshes are counted
  exactly; a culled object is counted as culled, not drawn; the GPU time of
  a pass arrives two frames later and is never waited for; the overlay
  levels switch.

### PE.2a The profiler in the editor [done]

- `YQLORA_PROFILE_ZONE`, ring buffers per thread, zones in the frame
  stages, systems and lifecycle phases, the "Profiler" window.
- Tests: nested zones keep their order and time; a zone of another thread
  goes to its own track; the self time of a zone is without its nested
  ones; nothing is written while the profiler is off; the history keeps
  only the last frames.

### PE.2b The profiler of a built game

- `--profile` with the local socket, the build option for Tracy.
- Tests: a capture sent over the socket arrives the same.

### PE.3 The console and variables

- `ConsoleVariable`, `ConsoleCommand`, engine variables over the settings,
  the console in a game and the panel in the editor, the Debug section,
  `debugDraw().screenText`.
- Tests: a variable set from the console changes its setting and the
  setting shows in the inspector; a "saved" one survives a restart; a
  "cheat" one is refused in a release build; a command gets its arguments
  converted and reports wrong ones; completion offers names by prefix.

### PE.4 Mesh optimization and levels of detail [done]

Done in step 17 (vegetation), before FO.2: trees need levels and impostors.

- meshoptimizer on import, the LOD chain in `MeshData` (cooked), import
  settings of levels, `_LODn` from files, choice by screen size, crossfade,
  the bias.
- Tests: an optimized mesh has the same set of triangles; each level keeps
  about its share of triangles; the level changes with the distance and
  the bias; shadows draw one level lower.

### PE.4b Impostors [done]

Done in step 17 (vegetation), after PE.4 and before FO.2.

A commit per part:

- **PE.4b-1 Baking and the resource** **[done]**. An impostor is made per mesh of a
  model, with the materials the model gives it. `Renderer::bakeImpostor`
  draws the mesh from the directions of an octahedron (a hemisphere or the
  whole sphere) into an atlas of frames with the `YQLORA_IMPOSTOR_CAPTURE`
  shader variant: `shade()` writes the surface instead of light, a channel
  set per pass (the RHI draws into one target), so a material with its own
  lighting still gives its colour; the pixels are read back, rows in
  texture coordinates, and the colour is spread into empty pixels of each
  frame so mipmaps do not pull the background onto the silhouette. By
  default 12 x 12 frames of 96 pixels; an emission atlas only for a mesh
  that glows.
  `ImpostorData` (`.yimpostor`, an engine loader, writing in the import
  library like terrain) holds the frames, the box and three atlases
  (base colour with alpha in sRGB, normal with depth, occlusion with
  roughness and metallic), compressed with zstd; its material (the
  built-in `Impostor` shader over these atlases) and the atlases are
  nested resources of the file.
- **PE.4b-2 Drawing** **[done]**. The impostors of a model live in one file
  next to it (`oak.glb.yimpostor`), its own resource is `ImpostorSetData`
  (mesh key to impostor); `ImpostorIndex` finds the impostor of a mesh
  through the resource database and remembers the answer until project
  files change. The impostor is the last level of the mesh: extract
  adds a quad (a built-in mesh) with the impostor material, so the
  prepass, shadows, motion vectors, the level fade and the instancing of
  PE.5 work as for any submesh. The vertex shader turns the quad to the
  camera (to the light in shadow maps), the fragment shader picks three
  frames around the view direction, blends them, shifts the lookup by the
  frame depth (parallax) and lights the surface through `shade()`. When
  to switch: a share of the screen, like the levels, with the renderer
  bias and the Graphics `lodDistanceScale`; the threshold
  (`ImpostorSettings::screenSize`, 0.08 by default) never rises above the
  last level of the mesh. The material has a coverage cutoff, so shadow
  maps draw it with its own depth variant and the quad turns to the light
  there too (the shader takes the viewer from the inverse view projection:
  shadow maps have no camera position).
- **PE.4b-3 The editor** **[done]**. The "Impostor" import setting of a model (frames,
  hemisphere), baking in the background in the editor one mesh per frame
  and again when the model or its materials change, the hidden file next
  to the model, the impostor in the model inspector, documents. `ImpostorBaking` (editor
  logic, `EditorApp` gives it the renderer) checks one model a frame:
  whether its impostors are stale is told by the content key in the file
  (`ImpostorSetData::source`: a hash of the meshes, materials, textures and
  settings), not by the cache revisions, which live only in memory; a
  model without the setting loses its file. The impostor file moves and is
  deleted with its model, Files do not show it, and the game package takes
  it with the model. A skinned mesh gets no impostor.
- Tests: a frame picked from the side is the side view of the model, from
  above the top view; an impostor in place of the model matches its
  silhouette and mean brightness within a tolerance; turning the camera
  around the impostor blends neighbour frames without a jump in
  brightness; the impostor is lit and casts a shadow like the model;
  changing the model rebuilds the impostor.

### PE.5 Instancing [done]

- Groups of equal submeshes (`batchDraws`) in the prepass, the main pass,
  shadows and probe capture, one instanced draw per group; the draws with
  instances are those of vegetation ([terrain](terrain.md), FO.1a).
- Tests: 1000 equal cubes are one draw call; a renderer with an override is
  drawn on its own; the picture on OpenGL equals the one with a draw per
  cube.

### PE.6 Occlusion culling

- The library, occluders from static meshes, the test of bounds on worker
  threads, the switch per camera and in Graphics.
- Tests: a cube behind a wall is not drawn, beside it it is; an object
  that comes out from behind the wall is drawn in the same frame; with the
  switch off everything is drawn.

### PE.7 Texture streaming

- Small mips first, large ones by screen size, the budget, dropping the
  least used, the counters in the statistics.
- Tests: a far object gets only small mips; coming close loads the large
  ones; over the budget the least recently used lose theirs; nothing is
  dropped below the smallest mips.

### PE.8 Crash reports

- The handlers on both platforms, cpptrace and the symbols of a build, the
  minidump, the report folder, the message on the next start, the autosave
  of the editor with restoring, `onCrashReport`.
- Tests: a child process that crashes on purpose (null access, abort,
  `std::terminate`) leaves a report with its stack, the log tail and the
  versions; the next start sees the report once; the autosave restores an
  unsaved change of a scene; a clean exit leaves no report.

### PE.9 Documents

This file (marks [done]), build (symbols and crash reports), rendering
(statistics, LOD, instancing, occlusion culling, streaming), resources (LOD and streaming in cooked
data), scripting (`YQLORA_PROFILE_ZONE`, console variables and commands,
`screenText`), project settings (Debug, the new Graphics fields), the guide
"Finding what is slow", README.
