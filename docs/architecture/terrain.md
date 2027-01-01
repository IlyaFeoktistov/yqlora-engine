# Terrain and vegetation

[Русская версия](terrain.ru.md)

Large outdoor ground sculpted and painted with brushes in the scene view,
with its own level of detail, collisions and holes; grass, flowers, bushes,
trees and rocks painted onto it and onto any surface, swaying in the wind.

## Decisions [planned: terrain and vegetation in the MVP, soft ground after it]

- **The terrain is a component and a resource.** `Terrain` (on `Node3D`)
  places and draws a `.yterrain` resource: the heights, the layers with
  their weights, the holes and the detail kinds with their densities of
  one square area. What the maps mean (which layer a weight channel is,
  which detail a density map is) lives in the same file as the maps, so
  they cannot disagree. The resource knows
  nothing about the scene; the component knows nothing about brushes; the
  brushes are the editor. Several terrains side by side make a larger
  world; a brush that crosses an edge changes both, so the edges match
  **[done]**: after every dab the samples the terrains share on an edge
  are brought together - to their mean on equal grids, a finer grid onto
  a coarser one otherwise.
- **The file** **[done]**. `.yterrain` is one binary file: the mark
  `YQTERRAN`, a JSON header (MessagePack) with the `FileFormat` version and
  the fields of `TerrainSettings` (size, resolution, weight resolution,
  height range, layers, the detail resolution and the detail kinds - the
  last two keys came without a new version: a file without them has no
  details), then the maps in file order (heights, holes, the weights of
  each layer, the density of each detail kind) in tiles of `kTerrainTile` x `kTerrainTile` (128)
  samples, each a zstd frame with its size and checksum. The engine reads
  it (`TerrainLoader`, zstd decompression is already in the game library);
  writing is in the import library (`TerrainFileWriter`, the editor): the
  writer keeps the compressed tiles of the last write with a hash of their
  content and compresses again only the changed ones, so a brush stroke on
  a file of hundreds of megabytes costs a few tiles. One file is copied,
  moved and versioned like any resource.
- **The maps** **[done]**: rows along +X, row after row along +Z of the
  terrain's local axes, sample (0, 0) at its corner. Heights and holes are
  `resolution + 1` samples per side, at the corners of the cells; a hole
  is 1 and keeps the height under it. A weight map per layer has
  `weightResolution` texels per side; the weights of a texel sum to 255.
- **Heights are 16 bits.** 0 to 65535 over the range `minHeight` to
  `maxHeight`: a 1 km range has 1.5 cm steps, the same as the common
  height map formats, so 16-bit PNG and RAW maps from other tools are read
  and written as they are **[done]**: `HeightImage` in the import library
  reads 16-bit and 8-bit PNG (stb_image) and RAW (little-endian, square)
  and writes 16-bit greyscale PNG (miniz) and RAW.
- **Level of detail: CDLOD.** A quadtree over the terrain picks for each
  node a level by its distance to the camera; all nodes draw one grid mesh
  with instancing, the vertex shader reads the height from the height
  texture and morphs vertices toward the coarser level near the edge of a
  level, so there are no cracks and no popping. It works with vertex
  texture fetch and the instancing of [particles](particles.md) (P.1) on
  the current RHI, without compute shaders. Normals come
  from the height texture in the fragment shader, so distant terrain keeps
  its relief.
- **Layers are materials of a kind.** A layer is a `.yterrainlayer`
  resource: albedo, normal and a packed mask (AO, roughness, height)
  textures, tiling in metres, an optional triplanar projection for steep
  slopes, and its physics material. A terrain blends up to `kMaxTerrainLayers` (8) layers by
  weight maps (two RGBA maps), with height blending (the higher texel of
  two layers wins at the border: stones stick out of sand). `Terrain` has
  a `material` on the built-in `Terrain` shader by default; a project's
  own terrain shader includes `<yqlora/terrain.glsl>` for the heights,
  normals and layers and shades them its way.
- **Collisions are Jolt's `HeightFieldShape`** **[done]** made by a
  `TerrainCollider` next to the `Terrain`: a collider like the others, so
  without a `RigidBody` above it the ground is a static body, and layers,
  contacts and rays work as for any collider. The same heights (cells are
  split by the diagonal from sample (x, z) to (x + 1, z + 1), in the
  render grid too, so the ground under a foot is the ground that is
  seen), holes as Jolt's no-collision value, and per cell the physics
  material of the layer with the largest weight at the cell's middle (a
  layer without its own takes the collider's `material`), so a car on
  sand and on asphalt behaves differently; `RaycastHit::terrainLayer` and
  `Collision::otherTerrainLayer` tell which layer was hit. The height
  range of the shape is the terrain's whole range, so edits from code are
  not clipped; its precision is the 16-bit step of the terrain. Jolt 5.7
  reads whole blocks, so the shape gets one more row and column without
  collisions beyond the edge.
- **Edits from code** **[done]** change a copy of the data owned by the
  `Terrain` (made on the first edit); the file and other terrains on the
  same resource do not see them. Every edit goes into the terrain's edit
  log (`TerrainEditLog`, the last 64 regions): the GPU copy writes only
  those regions into its textures and updates its height tree over them,
  the collision shape changes those blocks in place (`SetHeights`,
  `SetMaterials`) and wakes the bodies over them; a copy that fell behind
  the log is made anew. Ground raised by more than a body sinks into it
  does not push the body up: from below the height field has no surface.
- **RHI additions** **[done]**, each for all backends: texture arrays (the
  layers, made for [decals](decals.md)), `Device::writeTexture` - writing
  a region of the first mip of an existing texture or array layer
  (brushes change the GPU copy without making it again), the format `R16`.
- **Vegetation is two kinds of things.**
  - **Details** (grass, flowers, small stones): too many to keep one by
    one. The terrain keeps a density map per detail kind; instances are
    made only in cells around the camera, from the density and a hash of
    the cell (so the same grass stands in the same place every time), and
    drawn with instancing. Far away they fade out over `fadeStart` to
    `fadeEnd`. Without compute shaders the cells are filled on the CPU in a
    background job; with them later on the GPU, behind the same component.
    **[done]** A detail kind (`TerrainDetail`) is a mesh and a material,
    the number per square metre at full density, ranges of width and
    height, a tint between two colours, the fade, shadows and how much it
    leans with the slope. Cells are `kDetailCell` (8 m) squares; the main
    thread cuts out the heights, holes and density under a cell and a worker
    thread places its instances, so the brush may change the terrain
    meanwhile; a cell under an edit is rebuilt and the old one is drawn
    until the new one comes. The cells follow the camera of the first view,
    or the viewer the caller of `extractFrame` names (the editor camera).
    A density map has `detailResolution` texels per side; when the kinds
    change, a kind with the same mesh and material keeps its map.
  - **Instances** (trees, bushes, rocks, logs): few enough to keep. A
    `Foliage` component keeps the list of placed instances: a prefab, a
    position, a rotation and a scale. They are drawn with instancing by
    mesh and material, not as nodes; their colliders (from the prefab's
    colliders) are static bodies made in physics directly. Brushes put
    them on any surface (terrain, meshes, blockout), not only on terrain.
    Of a prefab an instance takes only its meshes and colliders; other
    components of the prefab are not run (a tree that has behaviour is a
    prefab placed as a node, not an instance); the hint of the new kind
    field says so.
  - **Colliders of instances** are one static compound body per cell of
    `kFoliageCell` metres, made by `Foliage` through `PhysicsWorld`
    directly: ten thousand trees are a few hundred bodies, not ten
    thousand components.
- **Distance.** Instances use the LODs of their meshes and are culled by
  distance per kind; far trees are drawn as impostors - pictures baked from
  every side (see [performance](performance.md), PE.4b).
- **Wind** sways details and instances in the vertex shader by
  `windBend` (see [wind](wind.md)); the stiffness is in vertex colours of
  the model or a material parameter.

## Terrain (`Terrain`)

- `data` (the `.yterrain`), `material`, `lodDistance` (the range of the
  nearest level; each next level covers twice the range), `lodError` (the
  tolerance of the distant shape in screen pixels), `castShadows`.
  Collisions - a `TerrainCollider` on the same node.
- The resource: `size` in metres and `resolution` (a power of two: 256 to
  4096; `resolution` + 1 samples per side), `minHeight`, `maxHeight`;
  `layers` (references to `.yterrainlayer`, in the order of the weight
  channels); `details` (detail kinds: a mesh or a billboard texture, a
  material, a size range, colour variation, a density scale, `fadeStart`,
  `fadeEnd`, `castShadows`, wind stiffness); the weight and density maps
  have their own resolution. The inspector of a `Terrain` shows and edits
  them as the resource's fields, through `ResourceEditing`.
- **Holes** are a bit map: a hole is not drawn and has no collision (caves,
  tunnel entrances, made with meshes). See [holes and caves](#holes-and-caves).

## Drawing [done]

- **Levels** (`TerrainLod`, CDLOD): a quadtree over the height grid, a
  leaf is `kTerrainNodeCells` (32) cells, each level up twice as large.
  A node is always drawn as its quarters (quadrants) with one grid of
  `kTerrainQuadrantGrid` (16) quads, one instance per quadrant; the nearest
  range is `lodDistance`, each next twice as far. The heights tree keeps
  the lowest and highest height of every node for its box, built once per
  revision of the resource and updated by edits over their region. Near
  the end of its range a level's vertices slide onto the grid of the level
  above (from `kTerrainMorphStart` of the range), so neighbours meet
  without cracks.
- **The distant shape stays.** The tree also keeps the error of every
  node: how far the full height grid strays from the grid of its level
  (the distance to the surface, not the vertical one: a sheer wall on a
  coarse grid shifts sideways by a cell, not by its height). It is an
  upper bound along the chain of levels: the error of a node is the error
  of its children plus the largest distance from the vertices of their
  grid to its grid (the distance to a triangle is convex, so between the
  vertices it is never larger). The ranges of the levels stretch from the
  LOD camera so that in no node of level L + 1 its error takes more than
  `lodError` pixels (by the projection of the camera and the height of the
  target) where the vertices of L already slide onto its grid. The ranges
  are shared per level (the shader slides by them), so the detail holds a
  ring around the camera up to the most visible place; an orthographic
  view keeps the finest level wherever the error shows. Shadows count by
  the main camera, GI probes by the face of the probe.
- **One draw per terrain and pass**: the main pass, the depth prepass, the
  shadow cascades and the capture of GI probes draw the grid with the
  quadrants picked by the frustum of the pass and the levels of the main
  camera, so a shadow lies on the same ground that is seen. The cascades
  reach up to the box of a shadow-casting terrain.
- **Maps in video memory** (`TerrainPass`): heights `R16`, holes and weights
  per resource and revision, released when the terrain is gone for a while.
- **Layers** (`TerrainLayerAtlas`): the textures of every layer of the frame
  are baked into a layer of three shared arrays (colour, normal, mask) of
  `kLayerSize` (1024); a layer used by several terrains lies once and is
  baked again only when it or its textures change.
- **Shader**: `<yqlora/terrain.glsl>` gives `terrainVertex()`,
  `terrainClipHoles()` and `terrainSurface(heightBlend, normalScale)`; the
  built-in `Terrain` shader and the "Terrain Shader" template in Files
  shade it. Without colour (depth, motion vectors) the layers are not read.
  The vertex input of a quadrant is location 10.

## Holes and caves

The terrain is a height field: one height over every point, so it cannot
overhang itself. A cave is a hole in the terrain plus the cave itself made
of meshes (a model or [blockout](blockout.md) shapes) under it; the hole
tools are there to make that join clean and reversible.

- **A hole keeps the ground under it.** The hole map is separate from the
  heights, so cutting does not change them: filling the hole brings back
  exactly the ground that was there, and sculpting under a hole is kept
  for when it is filled.
- **Drawing**: the edge of a hole follows the hole map read with bilinear
  filtering and cut per pixel (`discard` at 0.5), so it is a smooth line,
  not a staircase of cells; collision is per cell of the height field,
  which is as fine as the terrain's resolution.
- **Tools** (the Terrain panel): **Cut** and **Fill** brushes with the
  same size, falloff and stamp as the others (a stamp gives a cave mouth
  of any shape); **Cut by mesh** **[done]**: the meshes of the selected
  branches (a cave entrance prefab, blockout shapes) cut every terrain
  under them where they pass through its surface - a sample where the
  mesh has a surface both above and below the ground, so a closed shape
  stuck into the ground and an open tube of a cave mouth both work -
  with an optional margin, one undo step; **Fill all** under the
  selected meshes (every sample under their footprint) undoes that. A
  hole cut by mesh is plain hole map: moving the mesh later does not
  move the hole (cut again).
- **Seams**: the terrain skirt of a hole edge is not drawn, so the mesh of
  the cave mouth is what hides the edge; the material of the cave mouth
  may use the terrain layers (`<yqlora/terrain.glsl>`) to blend with the
  ground around it.
- **From code**: `setHoles(region, values)` and `holeAt` (a game that
  digs), applied to drawing and collision in the same frame.
- Overhangs and caves made of the terrain itself need a volume (voxel)
  terrain; that is not this plan.

## Brushes in the scene view

The Terrain panel shows the tools when a terrain whose data is a project
file is selected **[done]**; a tool button turns the brushes on (the
button of the current tool turns them off, Esc too), and then the left
mouse button in the scene view draws with the brush, `[` and `]` change
its size. The camera flies as always meanwhile (the right button and the
wheel). The brush works only while the Terrain tab is visible: on another
tab the scene view selects by click again, and on return the same brush
is chosen; the foliage brush behaves the same with its panel. A stroke
edits the terrain's own copy (`Terrain::setHeights`
and the like), so the picture and the collision follow it by regions;
before the first change of every tile the stroke keeps the tile as it
was. The end of a stroke is one undo step: the data go into the cache and
the `.yterrain` is written at once (`TerrainEditing`; the writer
recompresses only the changed tiles), undo puts the kept tiles back and
writes the file again. A `.yterrain` in the inspector shows its settings
(size, grid, height range, layers); they change on Apply, because a new
grid resamples every map (`resizeTerrain`: heights linearly, holes and
weights by the nearest sample, a new layer empty, a removed layer gives
its weight to the others).

- A brush has a radius in metres, `strength`, `falloff` (the share of the
  radius where it fades smoothly) and an optional stamp texture **[done]**:
  with a stamp the brush works by the red channel of the texture over a
  square two radii wide (rocks, craters, cave mouths), turned by its
  rotation; the top of the picture faces +Z of the terrain.
- **Sculpt**: raise and lower, smooth, flatten (to the height under the
  start of the stroke), set height **[done]**; terrace (steps of a set
  height, a set share of each step stays flat) **[done]**; erosion
  **[done]**: thermal (ground steeper than the angle of repose slides to
  lower neighbours until no slope is steeper; 120 steps a second, so it
  does not depend on the frame rate) and hydraulic (droplets after Beyer,
  2015: they run down the slopes, wash ground away where they carry less
  than they can and leave it where they slow down; a droplet lives 64
  steps and evaporates 5% a step, so it leaves its load along the way
  instead of a heap at the end), so painted mountains get ridges,
  gullies and screes. Erosion only moves ground inside the square of the
  brush, its total stays. A sculpting stroke keeps the heights in floats
  until it ends: small changes per frame are not lost to the 16-bit step.
  The noise brush (tool `Noise`) raises and lowers the ground by a
  `.ynoise` taken in world axes (`TerrainBrush::noise` and `toWorld`), so
  neighbouring strokes and terrains join without seams; see
  [noise](noise.md) (N.4c).
- **Paint**: a layer (weights stay normalized) **[done]**.
- **Holes**: cut, fill, cut by mesh, fill all (see
  [holes and caves](#holes-and-caves)) **[done]**.
- **Details** **[done]**: plant and mow the density of the chosen detail
  kind; planting keeps to the rules of placement below (no grass on a
  road), mowing goes down to nothing. The kinds are edited in the
  `.yterrain` inspector.
- **Instances** **[done]** - a Foliage panel of its own for a selected
  node with a `Foliage` whose data is a project file (`FoliageEditing`;
  without one - a "Create Foliage" button, as "Create > Foliage" in the
  scene tree and in Files). Painting brings the number of instances of
  the kind in the circle up to the density (per 100 sq. m), never closer
  than the spacing: holding the brush longer does not make it denser.
  Every try is a ray to the surface along its normal under the centre of
  the brush (`raycastSurfaces`: meshes and terrains), so instances stand
  on any surface; the scale is random within its range, the turn random
  around the vertical, with alignment - around the normal. Erasing
  removes instances of the kind (or of all kinds) in the circle. A stroke
  edits the copy of the component, the end of a stroke is one undo step:
  the history keeps the difference (the removed ones with their indices
  and the ones added at the end), not a copy of the file, and the
  `.yfoliage` is written at once. Kinds are edited in the `.yfoliage`
  inspector or added by the field of the panel: instances follow their
  kind (`remapFoliageKinds`), a removed kind takes its own away, and the
  models of a new prefab get an impostor.
- **Rules of placement** for paint **[done]**: a layer goes only where
  the slope and the height are within their limits and not over a chosen
  layer (cliffs get rock, grass not on roads); past a limit the weight
  fades over `kRuleSlopeFade` degrees and `kRuleHeightFade` metres.
  Instances have hard slope and height limits: an instance either stands
  or not.
- **Import and export** **[done]**, in the `.yterrain` inspector: 16-bit
  PNG and RAW height maps (0 to 65535 over the terrain's height range),
  8-bit PNG weight maps per layer (the other layers share the rest in
  their old proportion); the top of a picture is the +Z side, a picture
  of another size is stretched over the grid, an import is one undo
  step (`TerrainImages`).
- **"Create > Terrain"**: a flat terrain with a new `.yterrain` next to
  the scene, without layers (a plain white surface until layers are added).

## Soft ground: mud and snow

Slipperiness is already a physics material (low friction for mud, snow
and ice, which tyres take as their grip). Soft ground is more: wheels and
feet sink into it and it holds them back, and it keeps their marks - ruts
in mud, footprints and tracks in snow - that fill up again over time.

- **Softness is a field of the physics material**: `softness` (how deep a
  wheel or a foot sinks, metres at full load), `drag` (how much the ground
  holds back what moves through it) and `recovery` (seconds for a mark to
  fill up again; 0 - it stays). A terrain layer has its physics material,
  so a field of mud next to a road is painted with the brush of its
  layer; a mesh collider of a soft material is soft too, without marks.
- **Sinking and drag are physics**: a vehicle wheel's suspension contact
  goes lower by the softness under it and a drag force against its motion
  grows with the speed and the sinking; a `CharacterController` gets the
  sinking in its ground height and a slower top speed (`speed` times
  `1 - drag`). A car stuck in mud and a player wading through snow come
  out of these values, not of game code.
- **Marks are a deformation map over the terrain**: a height map of
  `kDeformTexels` per metre in tiles around the camera (only where
  something walked), written on the GPU by stamps: a wheel draws a rut
  along its path, a foot a print, a body lying in snow its shape. The
  terrain shader lowers its surface by the map and darkens or flattens
  the layer there (wet mud in a rut, packed snow in a track); the
  collision of the ground follows the map in the tiles near bodies, so a
  wheel in a rut is held by it. Old marks fade by `recovery`.
- **Snow depth comes from the weather**: with [weather](weather.md),
  `snowCover` gives the depth of fresh snow on soft snow layers, so a
  snowfall fills old tracks and a new walk leaves new ones.
- **Cost under control**: the map lives only in tiles around the camera
  and bodies on soft ground; a tile far from everything is dropped and its
  marks with it (a game that needs marks kept saves them through
  `deformation()`). Off in the Physics section for weak machines.

## From code

- `Terrain` **[done]**, in world x and z for a terrain turned only around
  Y: `heightAt(x, z)` and `normalAt(x, z)` (empty outside the terrain),
  `layerWeightsAt(x, z)` (what the ground is made of under a foot: sounds
  of steps, footprints), `layerAt(x, z)` (the layer whose physics material
  collides there), `holeAt`; `setHeights(region, metres)`,
  `setLayerWeights(layer, region, weights)`, `setHoles(region, values)`
  over a `TerrainRegion` (samples of the height grid, texels of the weight
  maps) for games that change the ground (craters, digging), applied to
  the GPU copy and the collision in the same frame; the changes of a
  running game are not written to the file. Where to change:
  `heightRegionAround(x, z, radius)` and `weightRegionAround` give the
  samples or texels under a square of the world clipped to the maps,
  `heightSamplePosition(x, z)` and `weightTexelPosition(x, z)` the world
  point of each (with its height), so a game needs neither the size nor
  the grid of the resource.
- `Foliage`: `instances()`, `add`, `remove`, `removeInRadius` (cutting
  trees, clearing a path; optionally of one kind only), `instanceAt(hit)`:
  a `RaycastHit` on an instance names the `Foliage` and its index.
- Details **[done]**: `Terrain::setDetailDensity(kind, region, values)`,
  for grass burnt or mown in a game; `detailRegionAround(x, z, radius)`
  and `detailTexelPosition(x, z)` say where, as for the weights.
- Soft ground: `Terrain::deformationAt(x, z)` (how deep the ground is
  pressed there), `stamp(shape, position, depth)` for marks of a game's
  own (a dragged sack, an explosion in snow), `deformation()` and
  `setDeformation()` to keep marks in a save; the fields of the physics
  material from code as any property.

## Where the engine ends and the game begins

The engine gives the terrain with its level of detail, layers, holes and
collisions, the brushes, grass and placed instances with wind, and the
queries above. Footstep sounds by layer, trees that fall when cut, a
crater under an explosion and digging are the game, built on
`layerWeightsAt`, `Foliage::remove` and `setHeights`.

## Phases (a commit per phase)

### TR.1 The terrain resource and RHI additions [done]

- `.yterrain` with tiles and zstd, its loader and writer,
  `.yterrainlayer`; texture arrays, region writes and `R16` in the RHI and
  the OpenGL backend.
- Tests: a written terrain loads back with the same heights, weights and
  holes; changing one tile rewrites only it; a file of an unknown version
  is refused; 16-bit PNG import and export give the same heights; a
  region write changes only that region of a texture (read back). A
  terrain layer is made in Files ("Terrain Layer") and edited in the
  inspector by the fields of its record.

### TR.2 Drawing with CDLOD [done]

- `Terrain`, the quadtree, the instanced grid with morphing, normals from
  heights, layers with height blending and triplanar slopes; frustum
  culling of quadtree nodes; shadows.
- Tests: the levels picked for a camera are within one step of each
  other across every edge (no cracks by construction); a terrain out of
  the frustum draws nothing; the number of draw instances stays within a
  bound for a 4 km terrain; one instanced draw per pass, shadows only from
  casters; on OpenGL a terrain is drawn with its holes and takes a shadow.

### TR.3 Collisions and queries [done]

- `TerrainCollider` with `HeightFieldShape`, holes, physics materials by
  layer, the layer in `Collision` and `RaycastHit`; `heightAt`,
  `normalAt`, `layerWeightsAt`, `layerAt`, `holeAt`, `setHeights`,
  `setLayerWeights`, `setHoles` with the edit log for the GPU copy and the
  collision; Jolt v5.7.0 (its `SetHeights` before it broke the block tree
  of a height field whose block count is not a power of two).
- Tests: a ball dropped on the terrain stops at `heightAt` within
  tolerance; a ball falls through a hole; a ray gives the height, the
  normal and the layer under it; `setHeights` from code moves a body
  resting there in the next steps and does not change the file or another
  terrain on it; a box holds on a grass slope and slides on ice, and on
  ice painted from code; a filled hole gives back the heights that were
  under it; a landing hears the layer; edits change only their region,
  weights keep their sum; the height tree updated over a region equals
  the one built anew; an edit writes its region into video memory without
  new maps.

### TR.4a Brushes: strokes, the panel, Create > Terrain [done]

- `TerrainBrushes` (raise, lower, smooth, flatten to the height under the
  start, set height, paint a layer, cut and fill holes), `TerrainEditing`
  (strokes with the tiles before, one undo step, writing the file, the
  settings of the resource), the Terrain panel and the brush circle in
  the scene view, the `.yterrain` inspector, "Create > Terrain" and
  "Terrain" in Files, terrains in the picking of the scene view
  (`Terrain::raycast`, a ray over the data without physics).
- Tests (logic without the interface): the brush is full inside and fades
  smoothly to nothing at the radius; raising with strength 1 for one
  second lifts the middle by its rate and leaves the outside alone;
  smoothing lowers the variance; flatten levels to the height under the
  start; a stroke is one undo step, written to the file, undone and
  redone; painting keeps weights whole; holes cut and fill; a new grid
  keeps the relief, layers keep or give up their weights; "Create >
  Terrain" makes a node with a new file centred under the view.

### TR.4b Brushes: terraces, erosion, stamps, rules [done]

- Terrace brush, thermal and hydraulic erosion (`TerrainErosion`),
  stamps, placement rules for paint, the heights of a sculpting stroke in
  floats; the noise brush moved to N.4.
- Tests: thermal erosion leaves no slope steeper than its angle of
  repose and keeps the total; hydraulic erosion moves ground downhill
  without changing its total, one seed gives one picture; a stamp raises
  by its mask, turned by its rotation; terraces are flat ledges and never
  go down; a rule keeps a layer off slopes steeper than its limit and off
  another layer.

### TR.4c Brushes: edges, holes by mesh, import and export [done]

- Edges of neighbouring terrains (a stroke edits every terrain under the
  brush and stitches the shared samples), cut by mesh and fill all,
  import and export of height and weight maps; a stroke, a cut and an
  import are one undo step over all terrains they change.
- Tests: raising and smoothing over an edge keep the edge heights of
  both terrains equal (one of them higher on its node), undone together;
  cut by mesh makes holes only where the mesh passes through the
  surface, the margin widens them, and fill all undoes it; a 16-bit PNG
  exported and imported gives the same heights, a smaller picture is
  stretched; an 8-bit weight map comes back the same and keeps the
  weights whole.

Details and instances sway from WD.2 (wind comes after vegetation).

### TR.5 Generating a whole terrain from noise [planned]

After vehicles and water (MVP step 20).

- "Generate" in the Terrain panel and `generateTerrain(terrain,
  TerrainGeneration)` from code fill the whole height map in one undo
  step from a `.ynoise` (fBm, ridged, warped - whatever the noise
  resource says) taken in world axes, so neighbouring terrains generated
  with the same noise join without seams. Settings: the height range
  (the noise 0..1 maps to `minHeight..maxHeight`), `seed`, an edge falloff
  (the ground rises to mountains or sinks to the sea towards the border,
  by a curve over the distance to it), keep-flat areas (boxes and
  splines: places for quarters and roads, with a blend width) and an
  optional erosion pass over the whole terrain (thermal, then hydraulic,
  with the brush settings of erosion and a number of droplets per
  square metre), done on worker threads with a progress bar.
- After generating, the layer rules paint the ground and the detail
  rules plant grass, as after a stroke.
- Tests: the same noise and seed give the same heights; two terrains side
  by side share their edge heights; heights stay inside the range; the
  falloff brings the border to its height; a keep-flat box stays at its
  height within a centimetre and blends over its width; erosion keeps the
  total of the ground and cuts gullies on a slope; one undo gives back the
  old heights.

### FO.1a Instanced meshes [done]

- A draw item may carry a list of instances (a transform in the axes of
  its owner and a tint each): one instanced draw of its mesh and material
  in the depth prepass, the main pass, the shadows and the probe captures.
  Every surface shader gets the variants `YQLORA_INSTANCED` (colour,
  depth, motion vectors); `standardVertex` takes the instance's transform,
  `instanceTint()` its tint. Instances shrink to nothing between a fade
  start and end from the camera of the main view (in shadows too, so a
  shadow does not outlive its blade). The GPU keeps the instances of an
  item by its ID and revision, so still grass is uploaded once. PE.5
  groups equal `MeshRenderer`s into the same draws (`batchDraws`).
- Tests: on OpenGL 100 instances of a cube give 100 cubes at their places;
  an instance's shadow falls where the instance is; the tint colours its
  instance only; an instance past the fade end is not drawn (nor its
  shadow), before the start it has its full size; a list with a new
  revision is uploaded again, an unchanged one is not.

### FO.1b Details [done]

- Detail kinds and density maps in the `.yterrain` (one more key of the
  header and maps after the weights, without a new version: a file without
  them has no details), cells of `kDetailCell` metres around the camera
  filled in a background job from the density and a hash of the cell,
  drawn as instanced items, fading; `Terrain::setDetailDensity`.
- Tests: the same cell gives the same instances every time; zero
  density gives none; the cells follow the camera and the far ones are
  freed; the number of instances in a cell follows the density within a
  tolerance; detail kinds and densities go through the file and back.

### FO.1c The detail brush [done]

- The detail kinds in the `.yterrain` inspector, painting and erasing the
  density of the selected kind in the Terrain panel, one undo step per
  stroke.
- Tests: a stroke raises the density under the brush by its strength and
  not outside; erase lowers it to zero; undo puts the tiles back.

### FO.2 Instances [done]

A commit per part:

- **FO.2a The list and drawing** **[done]**. `Foliage` (on a `Node3D`)
  draws the instances of a `.yfoliage` file (`FoliageData`: kinds - a
  prefab, shadows, `maxDistance`, `lodBias` - and instances - kind,
  position, rotation, scale - one after another as bytes, not scene
  records, since there are tens of thousands). `FoliageSystem` unfolds the
  prefab of a kind once and keeps its meshes with materials and places
  until the prefab file is read again. Extract picks the level of detail
  of every instance on its own (the impostor last, PE.4b) and gathers the
  instances of one mesh, level and submesh into one item with a list of
  this frame (`DrawItem::frameInstances`, uploaded once a frame into a
  ring, not kept between frames); shadows get their own lists one level
  coarser; an instance in a fade band carries its fade in the alpha of its
  tint, so neighbours fade on their own. `add`, `remove`, `removeInRadius`
  change a copy of the running game; the file is not written.
- **FO.2b Colliders and rays** **[done]**. One compound static body per
  `kFoliageCell` (`PhysicsFoliage`, see [physics](physics.md)) from the
  colliders of the prefab of each kind, `instanceAt(hit)`, a removed
  instance loses its collider in the next step or query.
- **FO.2c The brush** **[done]**. The instance brush on any surface with
  slope and height limits, erasing, undo per stroke, the Foliage panel,
  the `.yfoliage` inspector, "Create > Foliage"; a new kind turns on the
  impostor for the models of its prefab.
- Tests: the file keeps kinds and instances; `add`, `remove` and
  `removeInRadius` change the copy and not the file; 10 000 instances of
  one tree draw as one instanced item per level and material; instances
  stand at their places rotated and scaled, beyond `maxDistance` they are
  not drawn; on OpenGL they are seen where they stand and cast shadows;
  painted instances stand on the surface (terrain and mesh) up to the
  density, no closer than the spacing, and keep the slope and height
  limits; a stroke is one undo step and is written to the file, erasing
  leaves other kinds alone; a new kind turns on impostors for its models; a ray hits an instance and names it; a removed instance loses
  its collider in the next step; one body per cell.

### FO.3 Documents [done]

- "Terrain" and "Vegetation" guides ([a forest and a meadow](../guide/vegetation.md)), this file, the showcase quarter "Forest" **[done]**.

### SG.1 Soft ground in physics

- `softness`, `drag` and `recovery` of the physics material, sinking and
  drag of vehicle wheels and of `CharacterController`.
- Tests: a car on mud is slower at the same throttle than on asphalt and
  its wheels stand lower; a character on deep snow is slower; a hard
  material changes nothing.

### SG.2 Marks

- The deformation map in tiles, stamps of wheels and feet, the terrain
  shader and collisions by the map, fading by `recovery`, weather snow
  filling the marks, `stamp`, `deformation()`.
- Tests: a wheel leaves a rut along its path and a second pass deepens
  it; a mark fades in `recovery` seconds; a wheel in a rut is held by its
  collision; marks survive a save through `deformation()`; a tile far from
  bodies is dropped.

### SG.3 Documents and the showcase

- This file, physics, a guide "Mud and snow", a corner of the showcase: a
  muddy road with ruts and a snowy field with footprints.
