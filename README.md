# Yqlora Engine

[Русская версия](README.ru.md)

![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)
![Platforms](https://img.shields.io/badge/platforms-Linux%20%7C%20Windows-lightgrey.svg)

A 3D game engine with an editor, written in C++20.

> **Status:** early development.

## Roadmap

MVP: everything needed to build a small game prototype.

- [x] Scene tree, components, transforms, scene files
- [x] Renderer basics: meshes, editor grid, selection outline
- [x] Editor: project manager, scene tree, inspector, files, manipulators
- [x] Play / Stop in the editor
- [x] C++ scripts on nodes ([first script](docs/guide/first-script.md))
- [x] Building scripts from the editor, hot reload
- [x] Meshes from files (glTF) and textures ([importing a model](docs/guide/import-model.md))
- [x] Materials, custom shaders, lights, sky, sun and shadows ([your own shader, material and sky](docs/guide/shader-material-sky.md))
- [x] Prefabs with overrides, nesting and variants, creating objects in a game and a pool ([prefabs](docs/guide/prefabs.md))
- [x] Scene access from code, references in the inspector, events, timers, opening code in your editor ([first script](docs/guide/first-script.md))
- [x] Physics: bodies, colliders, triggers, queries, a character controller, joints, body chains ([physics](docs/guide/physics.md))
- [x] Cameras: third and first person, flight, following, shots with transitions, cursor capture ([cameras](docs/guide/cameras.md))
- [x] Ready gameplay components: walking, moving along a path, health and respawning, interaction, input contexts ([ready gameplay components](docs/guide/gameplay.md))
- [x] Blockout: shapes drawn and pulled in the scene view, grid materials, saving as a model ([blockout](docs/guide/blockout.md))
- [x] Particles: effects of modules with curves and gradients, a picture or a material, additive and lit particles, collisions, sub emitters, a preview in the scene view ([fire and smoke](docs/guide/fire-and-smoke.md))
- [x] Audio: sources in space with headphone (HRTF) sound, buses with effects, walls that muffle, reverb from the geometry and by zones, sound around obstacles, ambience zones, baked probes, hits and footsteps by surface, player volumes ([sound and music](docs/guide/audio.md))
- [x] Player interface: canvases, layout, text, buttons and fields, menus and pause, themes, a 2D view in the editor, settings of the player (display, graphics with AMD FSR 1, key rebinding, language), translations of a game, ready main, pause and settings menus ([player interface and menus](docs/guide/ui.md))
- [x] Running a game without the editor: a built folder with the player and a package, scene changes and loading in the background, saves, the game window, a splash screen, export and import of projects and scenes ([building a game](docs/guide/build.md))
- [x] Animation: any property of nodes and components on a time line, keys with curves, recording, a preview in the scene, events, playing from code and with the time scale; skeletons and skinned meshes from glTF with their animations, cross fades, layers with bone masks, additive poses, a ready character animator; IK of limbs, look, aim, chains and feet on the ground, ragdolls with muscles ([animating a door](docs/guide/animation.md), [a character that walks on stairs](docs/guide/character-ik.md))
- [x] Navigation: maps baked from the level in the background, paths, characters that walk around each other, costly areas, ladders and jumps, moving obstacles, walking by a click, gizmos of maps and paths ([characters that walk around obstacles](docs/guide/navigation.md))
- [x] Characters' AI: behaviour trees with a blackboard and a tree panel that shows the running branch in Play, ready leaves (walk, flee, wait, look, animation, a method of a component) and leaves of the game, sight with rays, hearing through walls, memory, factions ([an enemy that patrols and chases](docs/guide/enemy-ai.md))
- [x] Post-processing: auto exposure, bloom, TAA and FXAA, ambient occlusion, volumetric fog with light shafts and fog volumes, volumetric clouds with their shadows, live global illumination, depth of field, motion blur, lens flares and dirt, colour grading with .cube tables, outlines, toon materials, posterize and pixels, volumes that blend by place and weight, a game's own effects as materials ([post-processing](docs/guide/post-processing.md))
- [x] Decals: pictures on surfaces before lighting (colour, bumps, gloss, glow), own decal shaders, a pool of bullet holes and blood with a limit and fading, marks from particle hits, placing on the surface under the view ([bullet holes and dirt](docs/guide/decals.md))
- [x] Splines: smooth curves with roll and an even pace, objects and cameras along them, roads and pipes along them, placing prefabs, editing points and tangents in the scene view ([a road and a train](docs/guide/splines.md))
- [x] Terrain: height maps with levels of detail without seams, layers of ground blended by height, holes for caves, brushes for sculpting, terraces, scree and water erosion, painting by slope and height rules, height and weight maps from other programs, collisions with the material of the layer, changes from code ([a valley with a cave](docs/guide/terrain.md))
- [x] Vegetation: grass and flowers as terrain details that melt away in the distance, trees, bushes and rocks as instances with levels of detail and impostors, trunk colliders, a brush on any surface with density and slope and height limits, felling and planting from code ([a forest and a meadow](docs/guide/vegetation.md))
- [x] Noise: the same noise in scripts, noise resources and textures (seamless, normal maps), shaders, a terrain brush and turbulence of particles ([noise in scripts, materials and shaders](docs/guide/noise.md))
- [x] Wind: wind zones over the whole scene and local ones (a blast, a draught) with gusts that travel downwind and eddies, the same wind in code and in shaders, grass, bushes and trees sway together with their shadows, smoke and sparks drift with the wind, the field as arrows in the scene view ([wind](docs/guide/wind.md))
- [x] Cloth and ropes: flags, curtains, capes and ropes on Jolt soft bodies, pinning with a brush and to nodes, wind and air drag, a detailed mesh over a coarse one, a speed budget by distance and screen, a preview right in the editor ([cloth and ropes](docs/guide/cloth.md))
- [ ] Documentation: public API, engine internals, editor user guide

After the MVP: a photorealistic picture by default
([post-processing and photorealism](docs/architecture/rendering.md#photorealism-by-default-planned-after-the-mvp)),
then Luau scripts, then 2D, then visual scripting (blocks and links
instead of code, attached to a node like any other script).

Architecture: [overview and documents by subsystem](docs/architecture/README.md).

## Building

Requirements: CMake 3.26+, a C++20 compiler (GCC 13+, MinGW-w64 or Visual Studio 2022), Ninja.
Libraries are downloaded by CMake during configuration.

### Linux / WSL

```bash
sudo apt install build-essential cmake ninja-build libx11-dev libxext-dev libxrandr-dev \
  libxcursor-dev libxi-dev libxss-dev libxfixes-dev libxtst-dev libwayland-dev \
  libxkbcommon-dev libegl-dev libdecor-0-dev

make run    # build and run
make test   # build and run the tests
```

### Windows

```powershell
cmake --preset dev            # MinGW-w64 + Ninja; with Visual Studio use the vs2022 preset
cmake --build --preset dev
.\build\dev\bin\yqlora.exe
```

Engine build presets: `dev` (the default) is optimized, with symbols for
the debugger and `assert` checks; `debug` has no optimization, for stepping
through the engine itself, and is much slower; `release` is for shipping,
without checks.

The program starts without a console and logs only warnings and errors;
`yqlora.exe --debug` logs everything and shows the log in a console.

## Third-party

| Component | License |
|---|---|
| [SDL3](https://github.com/libsdl-org/SDL) | zlib |
| [glm](https://github.com/g-truc/glm) | MIT |
| [nlohmann/json](https://github.com/nlohmann/json) | MIT |
| [Dear ImGui](https://github.com/ocornut/imgui) | MIT |
| [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) | MIT |
| [cgltf](https://github.com/jkuhlmann/cgltf) | MIT |
| [stb_image](https://github.com/nothings/stb) | MIT or public domain |
| [MikkTSpace](https://github.com/mmikk/MikkTSpace) | zlib |
| [bc7enc_rdo](https://github.com/richgel999/bc7enc_rdo) | MIT or public domain |
| [xxHash](https://github.com/Cyan4973/xxHash) | BSD-2-Clause |
| [FastNoiseLite](https://github.com/Auburn/FastNoiseLite) | MIT |
| [glslang](https://github.com/KhronosGroup/glslang) | BSD-3-Clause and others (see its LICENSE.txt) |
| [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross) | Apache-2.0 |
| [AMD FidelityFX FSR 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR) | MIT |
| [Jolt Physics](https://github.com/jrouwe/JoltPhysics) | MIT |
| [miniaudio](https://miniaud.io), with its verblib reverb | public domain or MIT-0 |
| [stb_vorbis](https://github.com/nothings/stb) | MIT or public domain |
| [Steam Audio](https://github.com/ValveSoftware/steam-audio) | Apache-2.0; the libraries it bundles are listed in its THIRDPARTY.md |
| [FreeType](https://freetype.org) | FreeType License (FTL) |
| [HarfBuzz](https://github.com/harfbuzz/harfbuzz) | MIT ("Old MIT") |
| [msdfgen](https://github.com/Chlumsky/msdfgen) | MIT |
| [doctest](https://github.com/doctest/doctest) | MIT |
| [glad](https://github.com/Dav1dde/glad) (generated loader) | CC0-1.0 or WTFPL; Khronos parts Apache-2.0 |
| [Noto Sans](https://github.com/notofonts/latin-greek-cyrillic) font | [SIL OFL 1.1](assets/fonts/OFL.txt) |
| [Lucide](https://lucide.dev) icons | [ISC](assets/fonts/Lucide-LICENSE.txt) |

## License

[MIT](LICENSE)
