# Building and running a game

[Русская версия](build.ru.md)

Step 9 of the MVP: a game that runs without the editor. The editor builds a
folder that a player copies and starts: the player program, the game
module, the engine library and one package of resources.

Status marks: see [README](README.md).

## Decisions [done]

The design is the established one for shipping a game from an editor:
resources are cooked into runtime formats through an import cache, packed
into one archive addressed by ID, and run by a ready player program per
platform; nothing here is new.

- **The player** (`apps/player`, `yqlora-player`): the engine library in
  game mode (`ApplicationMode::Game`), without the editor, ImGui and the
  shader compiler. It is built with the engine for every platform the
  engine supports and shipped with the editor, so building a game copies
  it, renamed to the game, instead of compiling it. The same program
  started with `--project <folder>` runs a project from its source files,
  for testing a build without packing it.
- **The game module is compiled for each platform** it ships on, as any
  C++ code: the editor builds for the platform it runs on, and a game for
  another platform is built on that platform (or by its CI). The Build
  section lists the target platforms; a target not buildable here says so.
- **Cooking and the import cache**: every resource is converted once into
  its runtime form, and the result is kept in the project cache
  (`.build/cache/`, by the hash of the source file, its import settings and
  the version of the cooker). The editor loads from the cache too, so a
  large model or texture is converted once, not at every start, and the
  build reuses the same results. A changed source or setting cooks again.
  The runtime forms:
  - scenes and prefabs: a binary form of the same tree (versioned like the
    JSON, which stays the source for the editor and version control);
  - models and meshes: `ModelData` and `MeshData` as they are in memory,
    so the player never parses glTF;
  - textures: with their mip chain, compressed for the GPU (BC7 for colour,
    BC5 for normal maps, BC4 for single channels; RGBA8 where the device
    lacks the formats), so the GPU memory of textures drops about four
    times;
  - shaders: SPIR-V with its reflection and the material layout, so the
    player needs no glslang (SPIRV-Cross stays in the OpenGL backend);
  - materials, physics materials, themes, fonts: their source files as
    they are, read by the loaders of the game library (JSON and FreeType).
- **Two libraries**: `yqlora` is the game library, it reads only cooked data
  and the files above; `yqlora_import` (folder `import/`, the same
  repository) parses sources and cooks them: glTF (cgltf), images
  (stb_image), tangents (MikkTSpace), shaders (glslang), texture
  compression. The editor links both, a game module and a built game only
  `yqlora`; the player loads `yqlora_import` at run time for `--project`,
  if it lies next to it, like a game module.
- **The package** (`<game>.ypak`): a table of contents by `ResourceId`
  (offset, size, storage, compression with zstd per entry) and the
  entries, read through memory mapping. IDs are baked in: the table holds
  what the `.meta` files held (IDs of nested resources, import settings)
  and the project settings, so the player needs no `.meta` and no project
  folder; paths are kept for messages and the names of models.
- **What goes in**: everything reachable from the scenes of the build
  (references of properties, nested prefabs, materials, textures) and from
  the global nodes, plus folders marked "Always include" for resources a
  script finds by name. A resource missing from the package is an error of
  the build, not of the game at run time.
- **`ResourceSource`**: `ResourceCache` reads through a source: project
  files with the import cache in the editor and in `--project` runs, the
  package in a built game. Loaders and everything above them do not change.
- **Changing scenes**: `scenes().load(scene)` from a script switches the
  scene between frames, never in the middle of an update (the old scene
  stops, the new one starts on the next frame). `scenes().loadAsync(scene)`
  reads its resources on a worker thread and reports progress, so a loading
  screen can animate; loaders are functions of their input and run on any
  thread, the cache publishes their results on the main thread.
- **Global nodes**: prefabs listed in the project settings (General) are
  instantiated once at the start of a game and live across scene changes,
  for a game manager, music and a pause menu. They are in the same tree as
  the level, under a root from the engine, so a game has one world: one
  time, one player interface, one physics and one input stack (see
  [frame](frame.md#scenes-of-a-game-done)).
- **Saving game data**: `saveData().write(slot, value)` and `read(slot)`
  with a record, or `writeText` and `readText` with a format of the game,
  written atomically into the user data folder of
  the platform (`%APPDATA%`, `~/.local/share`); the editor and Play use a
  folder in the project cache, so tests of a game never touch the saves of
  a released one.
- **Display**: the Display section (resolution, window mode: windowed,
  borderless full screen, exclusive full screen, resizable, vsync from
  Graphics) is the default; a player's choice in the settings menu of the
  game is set through `display()` and kept in the user data folder.
- **Export and import**: a project or a scene can be carried to another
  project or another machine as one archive of sources (`.yexport`, a zip
  with paths relative to the project folder, so any archiver opens it).
  Project export is the whole folder without the cache (`.build/`) and the
  user settings. Scene or prefab export is the file itself and everything
  reachable from it by the same dependency walk as the package (prefabs,
  models, materials, physics materials, textures, shaders), together with
  the `.meta` files and the sources of scripts whose components are in
  the scene. The archive holds a file list with IDs and a format version.
  Import (Files, "Import archive") unpacks into a chosen project folder
  keeping the IDs, so references between the files stay intact; an ID
  already taken by another file in the project gets a new value, and
  references to it in the imported files are rewritten; the same file
  with the same ID and contents is skipped. Before importing, a window
  shows what will be added, skipped and given a new ID.
- **The engine splash**: a built game starts with an animated "Yqlora
  Engine" splash: the logo is drawn by the player interface renderer (no
  video file), appears with a short animation over a dark background and
  fades out, about two seconds. It covers the loading of the startup scene
  in the background (B.7) and ends when both are done; a key, a click or a
  gamepad button skips it after the first second. Only a built game shows
  it: Play in the editor and the player with `--project` never do (the
  player shows it with `--splash`, to check it). General > "Engine splash"
  (on by default) turns it off; the game may add its own splash screens
  after it (pictures with their durations), in the same section.
- **The built folder**: the player renamed to the game, the game module,
  the engine library (SDL is inside it), the Steam Audio library, the
  package, the shader pack and
  the translations of the engine, `licenses.txt` (the engine and its
  libraries), on Windows the runtime libraries of MinGW and the icon of
  the game in the executable. The player started with neither a project
  nor a package runs the game next to it, so the folder is moved and
  started as it is. Logs go to a file in the user data folder; a crash
  shows where it is.

## Where the engine ends and the game begins

The engine builds, packs, loads, switches scenes, keeps saves and applies
display settings. The game decides which scenes exist and when to switch,
what a save holds and when it is written, what its settings menu offers.

## Phases (a commit per phase)

### B.1 The player [done]

- `yqlora-player --project <folder>` opens the project, loads its game
  module and its startup scene into a playing scene. The module is the
  one given with `--module`, otherwise the newest library recorded by
  `yqlora_add_game_module` in `.build/*/yqlora_game_module.txt`; a project
  without one runs without scripts. `--frames N` exits after N frames,
  `--hidden` keeps the window hidden (tests), `--debug` opens a console
  and logs everything. `--scene <path>` starts that scene of the project
  instead of the startup one; `--stats <file>` measures the game: after
  120 frames of loading every frame goes into the frame statistics and the
  profiler, and on exit the file gets the averages (frame time with
  percentiles, CPU stages, GPU passes, draw counters, the most expensive
  zones).
- Exit codes: 0 done, 1 crash, 2 bad arguments, 3 no project, 4 no
  startup scene that loads, 5 a game module that does not load. Each
  failure is written to the log first.
- The user data folder is named by the latin letters and digits of the
  project name (the game is renamed, the saves stay). It holds the log
  and `settings.json`, the choices of the player (see
  [game interface](ui.md#ui10a-player-choices-and-graphics-done)).
- The Display section (width, height, window mode, resizable) is the
  default of the window. `Script::display()` sets resolution, window
  mode and vsync over it; the application applies them when the revision
  changes and keeps them in the user data folder. Window modes:
  windowed, borderless at the desktop resolution, exclusive full screen
  at the closest mode of the screen. The editor window does not follow
  the section.
- A crash shows a message box with its text and the path of the log.
- Tests: options parsing, the module search by its records, the data
  folder name, the choice of the player over the project and its file;
  the built player runs a created project for three frames and exits with
  0, with each error code for its case.

### B.2 Scenes, global nodes, saves [done]

- `SceneRequests`, a scene system: `load`, `reload`, `current`, and `start`
  for the owner of the game (the player, the Play copy), which builds the
  tree: the root `Game`, the global nodes, the level. The change of level is
  made in the new step `SceneSystem::endFrame`, after deferred tree changes.
- General > Global nodes: a list of prefabs.
- `SaveData` in the engine services (`Script::saveData()`): a record by its
  field names (a new field of a record reads an old save with its default)
  or a text; slot names of latin letters, digits, `_` and `-`, so a slot
  never leaves its folder; a file `<slot>.save` per slot, written through a
  temporary file. The folder is `saves` in the user data folder of a game
  and `.build/saves` of the project in the editor and Play.
- Tests: a scene switch requested in `onUpdate` happens after the frame,
  every component of the old scene gets `onStop`; a global node survives
  two switches; a save written and read back; an interrupted write leaves
  the old save.

### B.3 Cooking and the import cache [done]

Four commits: the game library can drop the importers only when everything
it reads is cooked.

#### B.3a The import cache [done]

- `ImportCache` between `ResourceCache` and the loaders: a loaded file is
  written to `.build/cache/<2 letters>/<key>.ycook`, the key is an XXH3-128
  hash of the file bytes, its import settings, its extension, the kind and
  the version of the loader (`ResourceLoader::version`). The dependencies
  of a file are written with the hashes of their bytes: a changed one is a
  miss. A damaged or old file is a miss, not an error.
- `CookedFormat` per kind (`CookedFormats`, versioned): scenes and prefabs
  (the JSON tree in MessagePack), meshes, models, materials, textures (for
  now the pixels as they are). A file is cached only if every resource in
  it has a form; the others are read from the source every time.
- `NestedLink` is data (key and field), not a function, so links are cached
  with the resource; `CookedFormat::link` writes the ID into the field.
- `ByteWriter` and `ByteReader`: little-endian, 64-bit lengths, a reader
  never reads outside its buffer and remembers a failure.
- Tests: a second load of a model reads the cache, not glTF, with the same
  data and links; a changed import setting cooks again, a damaged cache
  file too; the binary scene equals the JSON one; a reader stops at the
  end and at a wrong length.

#### B.3b Textures [done]

- `prepareTexture` on import: mips on the CPU (colour in linear light and
  weighted by alpha, normals averaged and normalized), then BC7 for colour
  and data, BC5 for normal maps, BC4 for masks (bc7enc and rgbcx of
  bc7enc_rdo), the rows of blocks on every core. HDR keeps half floats
  with mips: the engine has no BC6H encoder, and BC7 would clip its
  brightness.
- Import settings: "Usage" (`Color`, `NormalMap`, `Mask`; glTF sets it by
  the role of the image) and "Compress" (off for pixel art); a setting
  missing from `.meta` is the old behaviour, so no project upgrade.
- RHI: `Format::Bc7`, `Bc7Srgb`, `Bc5`, `Bc4`, `TextureDesc::mipsInPixels`,
  `DeviceLimits::bc7` and `bc4bc5`; OpenGL uploads every level
  (`glCompressedTexImage2D` for blocks), BPTC through the extension
  `GL_ARB_texture_compression_bptc` (glad generated with it). A device
  without a format gets the texture decoded to RGBA8 with all its mips
  (`decompressed`).
- `normalFromMap` takes X and Y and rebuilds Z, so shaders read normal
  maps only through it.
- Tests: a compressed texture keeps its colour within the format error; a
  normal map keeps its directions; the mip chain is complete and the last
  level is 1x1; a device without BPTC gets RGBA8.

#### B.3c Shaders [done]

- `ShaderData` cooked (`ShaderCooked`): SPIR-V of every stage and variant
  with the reflection and the material layout, so the shaders of a project
  go through the import cache. The version of the shader loader is derived
  from the hash of the engine shader sources: a project shader includes
  `<yqlora/...>`, and a new engine with changed sources cooks it again.
- The built-in shaders are cooked when the engine is built: one table of
  the programs of the passes (`enginePrograms`: shadows, output per tone
  mapping, atmosphere, environment lighting, interface, debug lines) and
  the built-in shader resources; `yqlora-shader-cook` (`apps/shader-cook`,
  run after it is linked, so after every new engine library) writes
  `assets/shaders.ycook` with the hash of the sources. The engine reads it
  on first use (`engineShaderPack`); a missing, damaged or stale pack is an
  error that says to rebuild the engine. A pass takes its program by name
  (`engineProgram`) and checks it against its C++ blocks there; the
  renderer has no compiler any more. The passes of the editor compile
  their own shaders, the editor keeps the compiler.
- The import cache writes a result also under the key of the import
  settings the loader has updated (the profile version of a shader), so
  the second start reads the cache.
- Tests: the cooked pack equals a fresh compile of every program and
  built-in shader (the same SPIR-V and reflection draw the same frame); a
  damaged pack is not read; a program that does not match the C++ blocks
  of its pass is refused; a cooked project shader equals the compiled one
  and a changed include cooks it again.

#### B.3d Two libraries [done]

- `import/` with `yqlora_import` (headers `yqlora/import/...`, its own
  export mark `YQLORA_IMPORT_API`): glTF with the model writer, images,
  texture preparation, tangents, the shader compiler, reflection and
  annotations, the cooking of engine shaders; cgltf, stb_image,
  MikkTSpace, glslang, SPIRV-Cross core and the BC7 encoder link only
  here. `yqlora` keeps the cooked forms, the BC7, BC5 and BC4 decoders,
  the loaders of JSON resources (moved to their subsystems: scene,
  material, physics) and fonts, the model data (`model/`).
- `SourceFormat` in the game library describes each source format
  (extensions, kind, nested kinds, version); the loaders of the import
  library (`SourceLoader`) and the game stub `CookedOnlyLoader` take them
  from there, so the key of the import cache is the same in both and the
  game finds what the editor cooked. The stub reads only the cache and
  says what is missing. `ResourceCache::addLoader` replaces the loader of
  the same extensions.
- The editor session adds the import loaders (`addImportLoaders`). The
  player loads `yqlora_import` from its folder at run time (the entry
  `yqloraAddImportLoaders`) and keeps it longer than itself; `--cooked`
  skips it, as a built game will.
- Tests: the game library has no symbols of glslang, cgltf, MikkTSpace, the
  BC7 encoder, the image decoder and the shader compiler (a CTest over
  `nm`; stb_image is looked up by our `decodeImage`, SDL has its own copy);
  a project cooked with the importer is read without it, and a file that
  is not cooked says that `yqlora_import` is missing; the player runs a
  project with `--cooked`.

### B.4 The package [done]

Two commits: the game reads a package first, then the editor builds one.

#### B.4a Reading a package [done]

- `.ypak`: a header (mark, version, where the table is), the entries and
  the table at the end, compressed with zstd (`zstd_decompress` in the game
  library, `zstd_compress` in the import library). An entry is compressed
  with a checksum when that makes it shorter, otherwise stored; a stored
  entry is read straight from the mapped file (`platform::MappedFile`).
  An entry holds the cooked resources of a file with the keys of nested
  ones (`writeCookedResources`, the same as in the import cache), or the
  file itself for kinds without a cooked form (physics materials, themes,
  fonts).
- `ResourceSource` under `ResourceCache`: `ProjectFolderSource` (files and
  the import cache) and `PackageSource`. The source reads the file bytes
  and gives them to the loader (`LoadRequest::bytes`), so the loaders of
  the game library never read a path.
- `Project::openPackage`: the name, the settings
  (`ProjectSettings::values`) and the resources with their IDs
  (`ResourceDatabase::restore`) come from the package; the project has no
  folder and writes nothing.
- The import library: `PackageWriter` writes entry by entry into a
  temporary file and puts it in place at the end; `packageEntryOf` makes
  the entry of a project file from a resource cache with the import
  loaders.
- The player runs a package with `--package <file>`, without the import
  library.
- Tests: entries come back as written, compressed only when it helps; a
  damaged header, table or entry is refused; a project with a model, a
  physics material and a scene loads from its package after its folder is
  deleted, with the links between nested resources intact; the player runs
  a package.

#### B.4b Building a package [done]

- `ResourceReferences`: the resources the data of a resource refers to,
  per kind, each function next to its data: scenes and prefabs (instances
  expanded as on loading, so the references of overrides are seen; the
  properties of nodes and components are read through the registry, the
  types of the game module included), materials (shader and textures),
  themes (through their record), fonts (fallbacks). `collectResourceIds`
  finds the references in any property value, lists and records included.
- The Build section (`BuildSettings`): scenes no field references and the
  "Always include" folders; the rest of the section comes with B.5.
- `collectPackageFiles` (the import library) walks from the references of
  all settings sections (the startup scene, the global nodes, the icon,
  the scenes of the build) and the files of the "Always include" folders;
  a file goes in whole, with the references of all its resources. Built-in
  and runtime IDs are skipped. A resource that is missing or not loaded is
  an error naming it and who refers to it, as is a project without a
  startup scene or an "Always include" entry that is not a folder.
  `buildPackage` writes the package only when nothing is missing.
- Tests: a built package holds exactly the reachable resources, the ones
  referenced only from a global node, from an override of a prefab
  instance and from an "Always include" folder too; a missing resource, a
  deleted file and a wrong folder fail the build with their names and the
  package is not written; the player runs a built package.

### B.5 Building from the editor [done]

Two commits: the build itself first, then its window.

#### B.5a The game build [done]

- The Build section gets the target systems (`GamePlatform`; the game for
  a system is built on it, the others are skipped with a note), the
  compiler options of the game module (optimized, without debug
  information and checks by default) and the output
  folder (empty: `.build/game` of the project, a folder per system).
- `GameBuild` (editor logic, its own thread, one build at a time, progress
  per step and cancel): the game module (`buildGameModule`, the same build
  as the scripts of the editor, with the compiler options of the section), the
  package (`buildPackage` with its own resource cache over
  `Project::snapshot`, so edits in the editor do not disturb it and no
  `.meta` is written), then the folder. The folder is assembled next to
  the old one and replaces it only when complete; a failed or stopped
  build leaves the old game.
- The player looks for the engine library next to itself (`$ORIGIN` on
  Linux); `builtGameOptions` names the package and the module of a built
  game, the player uses it when it gets neither `--project` nor
  `--package`. `licenses.txt` is put together when the engine is
  configured.
- Tests: the folder holds the player under the game name, the engine, the
  package, the shader pack and the licenses, and the built game runs; a
  second build cooks nothing; a missing resource stops the build and the
  previous game stays; the module is built with the compiler options of
  the section and the game with it runs; a failed module build stops with the
  compiler errors in the log; a stopped build leaves nothing half written.

#### B.5b The build window [done]

- Project menu: "Build Game" and "Build and Run" (Ctrl+Shift+B), not
  during Play. Unsaved changes are offered to be saved first: the build
  reads the scenes from disk and the current settings (`gameBuildSetup`:
  this system must be among the targets, scripts need the SDK). A modal
  window shows the step and its progress, "Cancel" asks the build to stop
  without freezing the editor; a failed build opens the log. "Build and
  Run" starts the built game from its folder (`GameBuildSetup::run`).
- While a game is built its thread reads the type registry, so the result
  of a script build waits and the game module is reloaded after it.
- "Always include" entries are typed or picked from the folders that hold
  resources (`PropertyHint::ProjectFolder`, `resourceFolders`).
- The icon (General > Icon) goes into the program on Windows: 256, 48, 32
  and 16 pixels, scaled by the covered pixels with their transparency
  (`ExecutableIcon`), written as `RT_ICON` and `RT_GROUP_ICON` resources.
- The import cache: a file read from it gets a new write time, and files
  unused for 30 days are removed when a project opens.
- Tests: the setup refuses a system that is not a target and scripts
  without the SDK; Build and Run starts the game; the icon pictures and
  resources are laid out right and the built program on Windows has them;
  a file of the import cache that is read stays, an old one is removed;
  the folders of resources are listed.

### B.6 Export and import [done]

Two commits: the archive and its logic first, then the windows.

#### B.6a Archives [done]

- `.yexport`: a zip (miniz, only in the editor) with paths from the
  project folder, the `.meta` of every resource and `yexport.json`: the
  format version, the kind (a project or resources) and the files with
  their IDs and the IDs of nested resources.
- `projectExport`: every file of the project but hidden ones (`.build`,
  `.git`) and `.meta`, which go with their resources. `resourceExport`: a
  scene or a prefab and everything it reaches (`collectReachableFiles`,
  the walk of the package from given roots), the sources of the scripts of
  its components (`TypeInfo::sourceFile`) and the project files they
  include (`#include "..."`, from the folder of the file, then from the
  project folder, as the build of the game module looks).
- `planImport` and `applyImport`: a resources archive goes into a chosen
  folder of the open project keeping its IDs; an ID taken by another file
  gets a new value and the references to it in the imported JSON files
  (scenes, prefabs, materials, themes, `.meta`) are rewritten; a file that
  already lies at its place with the same contents (after the rewrite) is
  skipped, so importing the same archive again changes nothing; another
  file at the same place makes the imported one take a free name
  ("Door 2.cpp"). `extractProject` unpacks a project archive into a new
  folder as it is.
- Tests: a scene archive holds exactly its dependencies and the scripts of
  its components with their headers; a scene imported into an empty
  project opens with the same references; importing again skips every
  file; an ID taken by another file is replaced and the references to it
  rewritten; a different file at the same place gets a free name; a
  project archive leaves out the cache and opens as a new project; a file
  that is not an archive is refused.

#### B.6b The windows [done]

- Export: "Export..." on a scene or a prefab in Files and "Export
  Project..." in the Project menu (unsaved changes are offered to be
  saved first), both through the "Save as" dialog of the system
  (`FileDialogs::showSaveDialog`, files filtered by extension).
- Import: "Import Archive" on the toolbar of Files, in the menu of a
  folder and of the empty space; the window lists every file with what
  happens to it (`importStatusKey`: added, skipped, a new ID, a new name)
  and imports on "Import"; the project resources are walked again.
- The list of projects: "Open Archive" unpacks a project archive into a
  new folder under the chosen location and opens it
  (`ProjectManager::importArchive`).
- Tests: the rows of the import window come from the plan; the list of
  projects unpacks a project archive, refuses a taken folder and an
  archive of resources.

### B.7 Loading in the background [done]

- `ResourceCache::requestFile` reads a file on a worker thread
  (`WorkerPool`, the cores but one): the bytes, the import cache and the
  loader. `publishLoaded`, called by `Application` before every frame,
  puts the results in on the main thread: the entries, the IDs from
  `.meta`, the links of nested resources. A source reads nothing the main
  thread changes (`PackageSource` keeps its own table of paths), and a
  task holds its source, import cache and loader, so changing the project
  during a load is safe. A loader with shared library state says
  `threadSafe() == false` (the shader compiler) and its files load on the
  main thread. Two threads may cook the same cache file: it is written
  with a temporary name of its own (`writeSharedFileAtomically`).
- `scenes().loadAsync(scene)`: between frames the references of what is
  read are walked (`ResourceReferences`, as for the package) and their
  files requested; a scene or a prefab is walked only when the prefabs of
  its instances are, so expanding them loads nothing on the spot (a cycle
  of prefabs is walked as it is when nothing else moves). When everything
  is read the level is switched as by `load`. `loading()` and
  `loadProgress()` (read files of the known ones, never decreasing) feed a
  loading screen; `load`, another `loadAsync` or `start` cancel the wait,
  what is read stays in the cache.
- Tests: a level of 50 textures loads while frames run and the old level
  keeps running, the progress grows to 1 and every texture is read before
  the switch; a switch during a load cancels it and the started reads
  finish without changing the level; a level already read switches after
  one frame.

### B.8 The splash screen [done]

- `SplashSequence` (`runtime/Splash`) runs the splashes in order: the
  engine one (General > "Engine splash", on by default), then the
  pictures of General > "Splash screens" (`SplashPicture`: a texture and
  its seconds, 0.5 to 10). Each fades in, holds and fades out; a key, a
  click or a gamepad button (`Input::wasAnythingPressed`) starts the fade
  out after the first second; the last one stays until the startup scene
  is read.
- The player draws them in `onFrameExtracted`: a `UiDrawList` over the
  dark background is added to the interface of the frame (`appendUi`),
  so the interface renderer draws them and the game tree does not exist
  yet. The logo is the built-in texture `kEngineLogoTexture` drawn by
  code like the other sprites; it grows in, the name rises under it,
  text through the font cache without a scene (`drawText` with a
  `FontCache`). A picture is fitted into the screen with its proportions.
- Meanwhile `ScenePreload` (the walk of `loadAsync`, taken out of
  `SceneRequests`) reads the startup scene, the global nodes and the
  pictures on worker threads; when the splashes end the game tree is
  built from the cache. Only a built game shows them; a project folder
  starts with the scene, `--splash` shows them there too.
- Tests: a built game shows the splash before the startup scene, a game
  with the setting off goes straight to the scene; a key skips the splash
  only after the first second; the splash stays while the scene is still
  loading; Play and `--project` never show it; the game's own pictures
  follow it in order.

### B.9 Documents [done]

This file, frame (scene changes, global nodes), resources (cooking, the
cache, the package, export and import), project (the cache folder), project settings
(Display, Build), scripting (`scenes()`, `saveData()`, `display()`), the
guide [building a game](../guide/build.md), README.

## Protecting a game [planned, after the MVP]

Keeping a released game from being copied without paying, and its
resources from being ripped. No protection holds forever: the aim is to
hold off cracking through the first weeks of sales, when most copies are
sold, and to stop casual copying and unpacking, without making the game
worse for those who bought it. The engine does not write its own DRM in the
league of Denuvo; it gives what such tools need and what a store already
offers, and layers of its own that cost little.

- **The engine stays compatible with commercial protectors.** Denuvo
  (licensed by the publisher from Irdeto, per title), VMProtect, Themida and
  the Steam DRM wrapper work on the finished executable. The engine
  guarantees that a protected build runs: no self-modifying code, no
  checks of its own executable that a protector would break, and the
  timing of protected code kept out of the hot loops of a frame (the
  protector is told which functions to cover through a list in the build
  settings, not by guessing).
- **A single executable for release.** The game module is a separate
  library for hot reload in the editor; a protector covers one file best.
  A release build links the engine, the player and the game module
  statically into one executable (`Build > Single executable`), with
  symbols stripped, hidden visibility and link-time optimization, so there
  is no exported table of game functions to read.
- **A protection step in the build.** After the executable is linked and
  before it is packed, the build runs the tools listed in the Build
  section of the project settings (a command line with the paths of the
  output); a failing tool fails the build. This is where Denuvo, a
  protector or a store's signing tool is applied, on any machine where the
  publisher has it installed.
- **The package is encrypted and signed.** Entries of the `.ypak` are
  encrypted (AES-256-GCM, a key per build, kept in the executable split
  and hidden, covered by the protector when there is one), and the table
  of contents is signed, so a changed or swapped resource is refused at
  load with an error. This stops ripping models and textures with a
  generic unpacker and modding the game where it is not wanted; a game
  that wants mods turns encryption off and reads mod folders.
- **Store ownership.** A `Store` service with one interface and a backend
  per store: Steamworks first (restart through Steam if not started from
  it, ownership of the app and its DLC), then EGS and GOG; without a
  backend everything is owned. The checks are calls a game makes where it
  wants them, not one switch at the start that is easy to patch out.
- **Not punishing buyers**: no online check is built in, a protected game
  runs offline; the cost of a protector on frame time is measured by the
  same frame statistics as everything else.

## Where the engine ends and the game begins (protection)

The engine gives the single executable, the protection step, the
encrypted and signed package and store ownership. Which protector to buy,
whether to use one, how a game reacts to a failed ownership check (a
message, a limited mode) and online checks on the game's own servers are
the publisher's and the game's.

### GP.1 Encrypted and signed package

- AES-256-GCM per entry, the key per build, the signed table of contents,
  the switch for games that want mods.
- Tests: an encrypted package loads the same resources as a plain one; a
  changed byte of an entry or of the table is refused with an error; a
  package of another build with another key is refused; the key is not
  found as plain bytes in the executable.

### GP.2 The single executable

- Static linking of the engine and the game module into the player for
  release, stripped symbols, hidden visibility, link-time optimization.
- Tests: the single executable of the test game runs ten frames and exits
  with code 0; it exports no symbols of game types; the debug build keeps
  the separate module and hot reload.

### GP.3 The protection step and store ownership

- The list of tools in the Build section run after linking, the list of
  functions to cover, `Store` with the Steamworks backend.
- Tests: a tool from the list runs on the output with its paths and a
  failing one fails the build with its output in the log; without a
  backend every app and DLC is owned; the Steamworks backend is checked
  against the Steamworks SDK test app in a manual check described in the
  guide.

### GP.4 Documents

- This section - [done], a guide "Protecting a game" (what each layer
  stops and what it does not, how to add Denuvo or a protector to the
  build).
