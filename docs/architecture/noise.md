# Noise

[Русская версия](noise.ru.md)

Procedural noise for the whole engine: in C++ and scripts, as a texture for
materials and as functions in shaders. One set of algorithms gives the same
values everywhere.

Status marks: see [README](README.md).

## Decisions [done]

- **One source of algorithms**: [FastNoiseLite](https://github.com/Auburn/FastNoiseLite)
  (MIT), pinned to a commit like the other libraries. It ships the same
  algorithms as a C++ header and as a GLSL file, so a noise built in C++ and
  the same noise computed in a shader agree (up to float precision). The
  engine does not write its own copies of the algorithms.
- **Settings are one record**, `NoiseSettings`, registered in the type
  registry. The C++ class, a script field, the noise resource and the noise
  texture all hold this record, so the inspector, the files and the
  scripts see one list of fields.
- **Three levels, not mixed**: `Noise` (values at points, no files, no GPU),
  the noise resource `.ynoise` (settings in a file, shared by scripts and
  textures), the noise texture `.ynoisetex` (an image made from a noise, a
  texture like any other for materials).
- **Values are in [-1, 1]** for every kind (`sample` clamps them: the
  Ridged and PingPong fractals overshoot by a float rounding error); a
  texture maps them to [0, 1] (or to [min, max] after normalizing).

## Settings [done]

`NoiseSettings` (a record, every field with a default and a range):

- `kind`: `OpenSimplex2`, `OpenSimplex2S`, `Cellular`, `Perlin`,
  `ValueCubic`, `Value`;
- `seed` (int), `frequency` (float), `offset` (vec3, moves the noise in
  space without changing its shape);
- fractal: `fractal` (`None`, `FBm`, `Ridged`, `PingPong`), `octaves`,
  `lacunarity`, `gain`, `weightedStrength`, `pingPongStrength`;
- cellular: `cellularDistance` (`Euclidean`, `EuclideanSq`, `Manhattan`,
  `Hybrid`), `cellularReturn` (`CellValue`, `Distance`, `Distance2`,
  `Distance2Add`, `Distance2Sub`, `Distance2Mul`, `Distance2Div`),
  `cellularJitter`;
- domain warp: `warp` (`None`, `OpenSimplex2`, `OpenSimplex2Reduced`,
  `BasicGrid`), `warpAmplitude`, `warpFrequency`, `warpFractal` (`None`,
  `Progressive`, `Independent`), `warpOctaves`, `warpLacunarity`,
  `warpGain`.

Enum values are written by name (`YQLORA_ENUM_NAMES`), so the files stay
readable and the C++ order can change.

## Noise in code [done]

```cpp
yqlora::Noise noise({.kind = NoiseKind::Perlin, .seed = 7, .frequency = 0.05f});
float height = noise.sample(x, z);          // 2D
float density = noise.sample(position);     // 3D, Vec3
Vec3 warped = noise.warp(position);         // domain warp alone
```

- `Noise` (`engine/include/yqlora/math/Noise.hpp`) is a value: settings in,
  numbers out. `sample` is `const` and safe to call from several threads;
  a copy is cheap (copies share the library objects, which `setSettings`
  replaces whole). The library has one fractal type per object, and the
  noise and its domain warp each have their own, so `Noise` holds two.
- `setSettings` replaces all settings at once; there are no setters per
  field that would leave the object half changed.
- A script takes a noise from a resource (`loadNoise(scene, ref)` from
  `NoiseResource.hpp`, with a `Ref<NoiseAsset>` field) or keeps its own
  `NoiseSettings` field, shown in the inspector like any record.
- Luau and visual scripts get `Noise` through the bindings generated from
  the registry, with nothing written by hand **[planned, with Luau]**: the
  registry registers methods of components only, and value types get them
  together with the bindings.

## Noise resource [done]

A `.ynoise` file (JSON, `FileFormat` version 1) holds one `NoiseSettings`:

```json
{
    "kind": "Perlin",
    "seed": 7,
    "frequency": 0.05,
    "fractal": "FBm",
    "octaves": 4,
    "version": 1
}
```

- Created in Files ("Create resource > Noise") through the creation window,
  lies anywhere in the project.
- A field missing in the file takes its default; a field the record no
  longer has is kept in the file and written back by the inspector (as
  with materials).
- A change raises the revision; noise textures that use it are made again:
  the texture loader reads the `.ynoise` by the path of its ID
  (`LoadRequest::pathOf`) and lists it in `LoadResult::dependencies`, so
  the import cache and `reloadChanged` see the change like an include of a
  shader.

## Noise texture [done]

A `.ynoisetex` file is a texture made from a noise. Material slots take it
like a `.png`: it has the texture kind, and `ResourceCache` keeps its
`TextureData`.

```json
{
    "noise": "4c1e07a95b3d2f60",
    "width": 512,
    "height": 512,
    "dimensions": "2D",
    "seamless": true,
    "seamlessBlend": 0.1,
    "invert": false,
    "normalize": true,
    "mapType": "Color",
    "bumpStrength": 8.0,
    "colorSpace": "Linear",
    "version": 1
}
```

- `noise` is a reference to a `.ynoise`, or the file holds its own
  `NoiseSettings` under `settings` when no shared noise is wanted; never
  both.
- `seamless`: the image tiles without a seam. FastNoiseLite has no 4D
  noise to sample on a torus, so the image is made larger and its edges
  are blended with the opposite ones over the `seamlessBlend` part of the
  size (0 to 1).
- `normalize`: the values of the image are stretched to [0, 1] by their
  real minimum and maximum.
- The noise is sampled at pixel coordinates: `frequency` is waves per
  pixel.
- `mapType`: `Color` (grey, one value in RGB) or `NormalMap` (a tangent
  space normal map from the height, strength `bumpStrength`, +Y up as the
  `normalMap` of `Standard` expects, always `Linear`).
- `dimensions`: `2D` now; `3D` (a volume texture) waits for 3D textures in
  the RHI.
- Making the image is synchronous, rows split between threads; the size is
  limited to 4096 x 4096. The loader is not `threadSafe` (it reads the
  resource database), so the image is made on the main thread; background
  making comes with background loading of such resources.
- The game package holds the finished image (the cooked `TextureData`), so
  the game needs neither the `.ynoise` nor the noise to make it.
- A gradient (colour ramp) on the output is a separate resource later; the
  file gets a `gradient` reference then, without a new format version.

## In shaders [done]

```glsl
#include <yqlora/noise.glsl>

fnl_state state = fnlCreateState(7);
state.noise_type = FNL_NOISE_PERLIN;
state.frequency = 0.05;
float value = fnlGetNoise3D(state, position.x, position.y, position.z);
```

- `<yqlora/noise.glsl>` includes the GLSL file of FastNoiseLite, unchanged
  (embedded at build time as `<yqlora/FastNoiseLite.glsl>` next to the
  engine library of shaders), behind an include guard. The names are its
  own, so its documentation applies as is. Unlike `Noise`, the values are
  not clamped: Ridged and PingPong overshoot 1 by a rounding error.
- A noise in the shader matches `Noise` with the same settings only for
  the library settings: `offset` and the domain warp of `Noise` are done
  by the shader itself (`fnlDomainWarp3D` with a state of its own).
- A material does not pass a noise resource to the shader: a shader keeps
  its parameters in the `Material` block like any other value, or samples
  a noise texture.

## Editor

- Both are created in Files ("Create resource > Noise" and "Noise
  Texture") through the creation window **[done]**.
- The inspector of a `.ynoise` shows the fields of `NoiseSettings` and a
  256 x 256 preview made again by a new revision, at most once per frame.
  An edit goes into the resource cache at once (`ResourceEditing`), the
  file is written when the edit is done, and then the files that read it
  are loaded again (`ResourceCache::reloadDependents`: by the list of
  dependencies, not by file times, which two quick writes can share)
  **[done]**.
- The inspector of a `.ynoisetex` shows the fields of
  `NoiseTextureSettings` and the finished image from the cache. The cache
  holds the image, not the settings, so `NoiseTextureEditing` reads them
  from the file and writes them back when the edit is done (and at most
  `ResourceEditing::kWritesPerSecond` times a second while dragging: a
  large image takes a while); the image is made again after the write. The
  inspector is chosen by the file extension before the kind of resource
  **[done]**.
- Writing either file keeps the fields the record does not have
  (`updateJsonFile`) **[done]**.
- Files shows a noise texture with its image as the icon 
  **[planned, with thumbnails of every texture]**: Files shows no picture
  of any file yet.
- The noise brush of the Terrain panel takes a `.ynoise` **[done]**.

## Phases (a commit per phase)

### N.1 Noise in code [done]

- FastNoiseLite added (C++ and GLSL files, one commit pinned), its licence
  in the third party list.
- `NoiseSettings` with its enums and names, registered as a record;
  `Noise` with `sample` 2D and 3D and `warp`.
- **Tests**: the same settings and seed give the same values twice; each
  kind gives values in [-1, 1] on a grid of points; a changed seed changes
  the values; `offset` moves the noise (`sample(p + offset)` of one equals
  `sample(p)` of the other); `NoiseSettings` goes through JSON and back.

### N.2 Noise resource and noise texture [done]

- `.ynoise` and `.ynoisetex` loaders, resource kinds, revisions and the
  dependency of a texture on its noise (a new noise revision makes the
  texture again).
- Making the image: `Color`, `NormalMap`, `seamless`, `invert`,
  `normalize`.
- **Tests**: a noise texture has the given size; `seamless` gives equal
  values on opposite edges; `normalize` gives a minimum 0 and a maximum 1;
  `NormalMap` of a flat noise is (0.5, 0.5, 1); a changed `.ynoise` makes
  a new texture revision; a material takes a noise texture in a slot.

### N.3 Noise in shaders [done]

- `<yqlora/noise.glsl>` in the engine library, compiled by the same
  compiler and profile.
- **Tests**: a shader with `noise.glsl` compiles; on OpenGL a full screen
  shader that writes `fnlGetNoise2D` gives the values of `Noise` at the same
  points within 1e-3.

### N.4 Editor and documents [done]

Done in three commits: N.4a the module `Noise` of particles, N.4b the
editor, N.4c the noise brush and the documents.

- Creating both resources in Files, inspectors with the preview, icons.
- The noise brush of the Terrain panel (see [terrain](terrain.md)): it
  raises and lowers the ground by a `.ynoise` in the world axes, so
  neighbouring strokes join without seams. Test: a stroke adds the noise
  values times the strength at the samples of a full-strength brush.
- Documents: this file (marks [done]), resources, project (the two
  formats), the guide "Noise in scripts, materials and shaders", README.
