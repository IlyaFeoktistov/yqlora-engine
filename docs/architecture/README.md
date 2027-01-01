# Architecture

[Русская версия](README.ru.md)

Contracts of the engine subsystems, one document per subsystem. Each changes
together with the code it describes.

Status marks: **[done]** implemented, **[next]** the next stage of work,
**[planned]** later, with the step it belongs to. **[temporary]** marks a
list of fixes rather than a description: it is removed once done, and the
documents keep only how the engine works.

| Document | What it covers |
|---|---|
| [Scene](scene.md) | nodes, components, resources, lifecycle, references and serialization |
| [Types and reflection](reflection.md) | type registry, properties, methods, types declared at run time |
| [Engine context and the frame](frame.md) | engine services, game time, scene systems, the order of a frame |
| [Rendering](rendering.md) | cameras, layers, views, the RHI, shaders, Prepare and the render graph |
| [Post-processing](post-processing.md) | auto exposure, bloom, anti-aliasing, depth of field, grading, lens flares and dirt, light shafts, ambient occlusion, volumetric fog, clouds, global illumination, volumes, stylised looks, a game's own effects |
| [Graphics settings](graphics-settings.md) | what the player chooses about the picture: anisotropic filtering, anti-aliasing, presets, effects |
| [Hair and fur](hair.md) | hair cards and their shader, spring bones, fur shells |
| [Shader graph](shader-graph.md) | shaders from blocks compiled to `.yshader`, the graph editor shared with visual scripts (after the MVP) |
| [Shaders, materials and lights](materials.md) | shaders, materials and their slots, lights, sky and atmosphere, ambient light, shadows, glTF materials |
| [Noise](noise.md) | noise in code, scripts, textures and shaders from one set of algorithms |
| [Animation](animation.md) | the animation resource, `AnimationPlayer`, the Animation panel with keys, skeletons, blending of poses, IK, ragdolls |
| [Particles](particles.md) | particle effects: the effect resource, `ParticleEmitter`, instanced drawing |
| [Performance and debugging](performance.md) | frame statistics, the profiler, the console, levels of detail, impostors, instancing, occlusion culling, texture streaming, crash reports |
| [Decals](decals.md) | pictures projected onto surfaces in the surface shader, a pool of short-lived decals |
| [Time of day and weather](weather.md) | the clock, the sun, the moon and stars, weather states with zones, rain and snow, wet and snowy surfaces (after the MVP) |
| [Water](water.md) | floating, currents, under water, waves known to code, the water shader template (after the MVP) |
| [Video](video.md) | WebM video on textures and the screen, with sound (after the MVP) |
| [ECS](ecs.md) | mass objects as a second layer beside the node tree: a flecs world per scene, instanced rendering, physics, prefab baking (after the MVP) |
| [Wind](wind.md) | wind zones, gusts, one wind field for vegetation, cloth and particles on the CPU and the GPU (after the MVP) |
| [Terrain and vegetation](terrain.md) | height map terrain with LOD, layers, holes, brushes; grass and placed trees and rocks (after the MVP) |
| [Game interface](ui.md) | controls, layout, text, themes, focus and input, menus and run-time settings (step 8) |
| [Audio](audio.md) | clips, sources and the listener, buses and effects, voices (step 7) |
| [Documentation and the release](documentation.md) | API reference, the site, the editor guide, the tutorial, release 0.1.0 (step 10) |
| [Building](build.md) | the player, cooking and the import cache, the package, scene changes and loading in the background, saves, the game window, the splash screen, export and import (step 9) |
| [Physics](physics.md) | rigid bodies, colliders, contacts and triggers, queries, the character controller, joints (step 6) |
| [Cameras](cameras.md) | camera rigs: flight, first and third person, following, transitions between shots (after step 6) |
| [Ready-made gameplay components](gameplay.md) | player walking, moving along a path, health and respawning, interaction - add and it works (after cameras) |
| [Blockout](blockout.md) | grid materials, block shapes, drawing and pulling a test level in the scene view (after the ready-made gameplay components) |
| [Cloth and ropes](cloth.md) | soft bodies: cloth and soft ropes with pinning, wind and a speed budget (after the MVP) |
| [Navigation and player control](navigation.md) | navigation map, path finding, agents, walking by mouse click |
| [Testing a game](game-testing.md) | tests of a game's logic on real scenes with simulated input, the panel and the command line (after the MVP) |
| [Splines](splines.md) | curves in a scene, movers and cameras along them, meshes and prefabs built along them |
| [World streaming](streaming.md) | additive scenes, cells loaded and unloaded around the player, state of cells, moving the origin (after the MVP) |
| [Characters' AI](ai.md) | behaviour trees, the blackboard, perception, factions |
| [Vehicles](vehicles.md) | wheeled and tracked vehicles over Jolt, the ready controller, boats and sailing ships, damage |
| [Explosions and destruction](destruction.md) | explosions with falloff and cover, buildings cut in the editor that break and collapse by a support graph |
| [Portals](portals.md) | pairs of openings seen and gone through, rays, sounds and paths through them, placing from code |
| [Cutscenes and the timeline](cinematics.md) | tracks of animation, cameras, sound, subtitles and events over time (after the MVP) |
| [Accessibility and subtitles](accessibility.md) | subtitles, captions of sounds, text size, colour blind modes, hold or toggle (after the MVP) |
| [Multiplayer](networking.md) | server authority, replication from the registry, remote calls, prediction (after the MVP) |
| [Platforms](platforms.md) | macOS, Android, iOS, the web, touch input; consoles as private modules (after the MVP) |
| [Scripts](scripting.md) | C++, Luau, visual scripts, hot reload, scene access from code, timers |
| [Prefabs](prefabs.md) | prefabs with overrides, nesting and variants, creating objects in a game |
| [Events](events.md) | events of components from code and wired in the inspector |
| [Editor](editor.md) | parts of the editor: session, document, Play, panels |
| [Code editor](code-editor.md) | the Scripts tab: Luau with highlighting and hints, later shaders |
| [Plugins](plugins.md) | ready-made scripts, scenes and resources from the plugin repository, the plugin manager |
| [Project settings](project-settings.md) | settings of a game kept in its project |
| [Project and file formats](project.md) | the project folder, JSON files, format versions, upgrading a project |
| [Resources](resources.md) | resource IDs, `.meta` files, built-in resources, meshes and textures from files, the resource cache |
| [Localization](localization.md) | language files, keys, `tr()`, translation rules |
| [Input](input.md) | raw input, input actions and bindings, contexts with the cursor, gamepads |

How the code is written (layout, design rules, style, commits) is in
[CONTRIBUTING](../../CONTRIBUTING.md).

## Order of work [planned]

The rest of the MVP, in this order; each stage has its plan with phases
(a commit per phase) in the document of its subsystem.

1. **Scripts and prefabs** **[done]**: scene access from code (SA.1, SA.2), IDs
   (PF.1), references in the inspector (SA.3), events (EV.1, EV.2), timers
   (T.1, T.2), prefabs (PF.2 to PF.5), the external code editor (CE.1,
   CE.2), then the documents of the stage (SA.4, PF.6, EV.3, T.3, CE.3). See [scripting](scripting.md),
   [prefabs](prefabs.md), [events](events.md), [editor](editor.md).
2. **Physics** (step 6) **[done]**: [physics](physics.md), the guide [physics](../guide/physics.md).
3. **Descriptions and the type picker** **[done]** (PD.1, AC.1): a tooltip with what a
   field does and its usual values, see
   [editor](editor.md#descriptions-of-properties-done); a
   window of components and nodes on shelves with icons and descriptions,
   see [editor](editor.md#adding-components-and-nodes-done).
4. **Cameras** (after step 6) **[done]**: [cameras](cameras.md), the guide [cameras](../guide/cameras.md); shake (CAM.5) comes after noise.
5. **Ready-made gameplay components** (after cameras) **[done]**: [ready-made
   gameplay components](gameplay.md), the guide [ready gameplay components](../guide/gameplay.md):
   GM.1 (walking with keys), GM.2 (moving along a path),
   [input contexts](input.md#input-contexts-done) (IC.1), GM.3 (health and respawning) and GM.4 (interaction); GM.5 (the on-screen
   hint) is in step 8, GM.6 ("Make it mine") comes after Luau.
6. **Blockout** **[done]**: [blockout](blockout.md), the guide [blockout](../guide/blockout.md).
7. **The game interface** (step 8) **[done]**, with settings at run time and the menu templates (UI.10): [game interface](ui.md), the guide [player interface and menus](../guide/ui.md).
8. **Running a game without the editor** (step 9) **[done]**: [building](build.md), the guide [building a game](../guide/build.md).
9. **Particles** **[done]**: [particles](particles.md), the guide [fire and smoke](../guide/fire-and-smoke.md); the module `Noise`
   came with noise (N.4a).
10. **Audio** (step 7) **[done]**: [audio](audio.md), the guide [sound and music](../guide/audio.md).
11. **Animation, skeletons, IK and ragdolls** **[done]**: [animation](animation.md), the guides
   [animating a door](../guide/animation.md) and
   [a character that walks on stairs](../guide/character-ik.md).
12. **Navigation and characters' AI** **[done]**: [navigation](navigation.md),
   [AI](ai.md); AI walks the navigation map, so they come together. The
   guides [characters that walk around obstacles](../guide/navigation.md)
   and [an enemy that patrols and chases](../guide/enemy-ai.md).
13. **Post-processing** **[done]**: [post-processing](post-processing.md), the guide [post-processing](../guide/post-processing.md); realistic
   by default, stylised (cartoon, pixels) by its parameters; ambient occlusion,
   volumetric fog with light shafts, clouds, live global illumination, lens flares
   and dirt.
14. **Decals** **[done]**: [decals](decals.md), the guide [bullet holes and dirt](../guide/decals.md);
   in the surface shader before lighting, own decal shaders, a pool of
   short-lived marks, marks from particle hits.
15. **Splines** **[done]**: [splines](splines.md), the guide [a road and a train](../guide/splines.md);
   curves with roll and an even pace, movers and cameras along them, meshes
   and prefabs along them, editing in the viewport.
16. **Terrain** **[done]**: [terrain](terrain.md), the guides [a valley with a cave](../guide/terrain.md) and [a forest and a meadow](../guide/vegetation.md);
   heights, level of detail, collisions, brushes.
17. **Vegetation** **[done]**: [terrain](terrain.md) (FO.1a to FO.3): grass, bushes, trees and rocks
   painted on the terrain and on any surface; they stand still until wind. Before
   the trees (FO.2) - levels of detail and impostors of
   [performance](performance.md) (PE.4, PE.4b): far trees are baked pictures.
18. **Noise and wind** **[done]**: [noise](noise.md) (N.1 to N.4, with the module `Noise` of
   particles, the guide [noise in scripts, materials and shaders](../guide/noise.md)), [wind](wind.md) (WD.1 to WD.3, the guide [wind](../guide/wind.md)): vegetation and cloth sway in it.
19. **Cloth and ropes** **[done]**: [cloth](cloth.md), guide [cloth and ropes](../guide/cloth.md).
20. **Vehicles and water**: [vehicles](vehicles.md), with damage: dents, loose and lost parts,
   broken glass; [water](water.md) (WT.1 to WT.4): floating, waves, the sea to the horizon;
   boats and a sailing ship; in the showcase world a car at the spawn, a test ground
   with ramps and bumps, the sea with a ship to steer; then a whole terrain generated from
   noise ([terrain](terrain.md), TR.5).
21. **Explosions and destruction**: [explosions and destruction](destruction.md) (DS.1 to DS.7):
   push, cover, damage and camera shake of an explosion, buildings that break and collapse.
22. **Portals**: [portals](portals.md) (PT.1 to PT.6): seeing and going through a pair, rays,
   sounds and paths through portals; the view through a plane that mirrors use.
23. **Graphics settings**: [graphics settings](graphics-settings.md) (GS.1 to GS.3):
   anisotropic filtering, anti-aliasing, quality presets, every effect for the player.
24. **Time of day**: [weather](weather.md) (WE.1): the clock, the sun
   and the moon, nights; the weather itself comes after the MVP.
25. **Reflections and material templates**: [materials](materials.md#reflections-planned)
   (RF.1 to RF.4): reflection probes, mirrors, glass and metal.
26. **Performance and debugging**, with crash reports: [performance and debugging](performance.md).
27. **Gamepad vibration**: [input](input.md#gamepad-vibration-planned).
28. **Baked lighting**: [materials](materials.md#baked-lighting-planned).
29. **Checking the whole MVP**: every step tried in the live editor and
   in a built game, the bugs found fixed, before the release.
30. **Documents and version 0.1.0** (step 10): [documentation and the release](documentation.md).

After the MVP, by importance; each later item waits for what it builds on:

1. **Testing a game**: [testing a game](game-testing.md).
2. **Data tables**: [resources](resources.md#data-tables-planned-after-the-mvp): rows of items,
   enemies, lines edited as a table and read from code.
3. **Cutscenes and the timeline**: [cutscenes](cinematics.md), needs
   animation and audio.
4. **Accessibility and subtitles**: [accessibility](accessibility.md).
5. **World streaming**: [world streaming](streaming.md).
6. **Weather**: [weather](weather.md); it needs wind and particles; ocean waves by
   spectrum (FFT) of [water](water.md) after compute shaders.
7. **Hair and fur**: [hair](hair.md) (HR.1 to HR.4): hair cards, spring bones (they feel the wind), fur shells.
8. **Luau**.
9. **Video**: [video](video.md).
10. **ECS**: [ECS](ecs.md), thousands of objects of one kind (crowds, units,
    bullets); it needs the instancing of particles.
11. **Soft ground: mud and snow**: [terrain](terrain.md#soft-ground-mud-and-snow): wheels and
    feet sink and leave ruts and tracks; needs terrain and vehicles.
12. **The rest of the photorealism stage**: [rendering](rendering.md#photorealism-by-default-planned-after-the-mvp).
13. **The shader graph, 2D, visual scripts**: [shader graph](shader-graph.md)
    (it needs the time of wind and the depth sampling of post-processing),
    visual scripts on its graph editor.
14. **Multiplayer**: [multiplayer](networking.md).
15. **Platforms**: [platforms](platforms.md), after the Vulkan backend.
16. **Hardware ray tracing (RTX)**: [rendering](rendering.md#hardware-ray-tracing-planned-after-the-vulkan-backend),
    after the Vulkan backend: shadows, reflections, AO and GI by rays, each with a raster fallback.

Protecting a game comes before the first game is sold
([building](build.md#protecting-a-game-planned-after-the-mvp)).

[Plugins](plugins.md) come last, after everything above.

## Code layout

Each subsystem is a folder of its own and registers its own types
(`registerSceneTypes`, `registerRenderTypes`, `registerProjectTypes` in `internal/`);
`registerEngineTypes` in `core/` only calls them in order. Public headers are
in `include/`, headers for the engine and the editor only in `internal/`,
`src/` holds only `.cpp` files. The same holds outside the engine: the editor
logic (`editor/include/yqlora/editor/`, `editor/src/`), the editor interface
(`editor/ui/include/yqlora/editor/ui/`, `editor/ui/src/`) and the OpenGL
backend (`backends/opengl/internal/yqlora/opengl/`, `backends/opengl/src/`,
namespace `yqlora::opengl`, so the classes of the future Vulkan and D3D12
backends do not clash by name; a backend holds only the RHI device and the
ImGui integration).
Headers are always included as `"yqlora/<part>/X.hpp"`.

```
engine/include/yqlora/core/        engine services, engine types, log, version
engine/include/yqlora/reflection/  TypeRegistry, Property, Method, component rules
engine/include/yqlora/scene/       Node, Node3D, Transform3D, Component, Scene, scene systems
engine/include/yqlora/project/     Project, ProjectSettings, SettingsSection, GeneralSettings
engine/include/yqlora/scripting/   Script, ModuleRegistrar; GameModule in internal/
engine/include/yqlora/render/      Camera3D, MeshRenderer, RenderSystem, lights, Environment
engine/include/yqlora/material/    MaterialOverrides, SharedMaterial (materials from scripts)
engine/include/yqlora/physics/     RigidBody, colliders, joints, PhysicsChain, PhysicsWorld
engine/include/yqlora/camera/      CameraRig, rigs, CameraDirector, CameraSystem
engine/include/yqlora/audio/       AudioSource, AudioListener, zones, AudioWorld, buses
engine/include/yqlora/ui/          Control, UiCanvas, containers, UiSystem; Label, Button [step 8]
import/internal/yqlora/import/     yqlora_import: glTF, images, texture cooking, shader compiler
examples/scripts/                  example game module (Rotator), built as game.dll / libgame.so
```

Platform and interface **[done]**: the interface layer (`UiLayer`, Dear
ImGui) lives in `ui/` and gets window events through `WindowEvents::onEvent`,
so the window knows nothing about ImGui; system dialogs are the platform
`FileDialogs`, not part of `Window`; upgrading a project to the current format
is the free function `upgradeProject` of `project/`.
