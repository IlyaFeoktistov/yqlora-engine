# Audio

[Русская версия](audio.ru.md)

Step 7 of the MVP: sounds and music of a game, in space and on the
interface, mixed through buses with their volumes and effects, on
[miniaudio](https://miniaud.io) (MIT or public domain).

Status marks: see [README](README.md).

## Decisions [done]

The design is the established one for game audio: clips as resources,
sources and a listener as components, a tree of buses with effects, voices
limited by priority; miniaudio is wired through its high-level engine as
its documentation recommends. Nothing here is new.

- **One audio engine per program** (`ma_engine` in `EngineServices`, on the
  default output device); each scene has an `AudioWorld` system that keeps
  its sources and its listener. Only the Play copy and a game make sound;
  the edited scene is silent, and the editor has a mute button for Play.
- **`AudioClip`**, a resource: WAV, FLAC and MP3 (decoders of miniaudio),
  Ogg Vorbis (stb_vorbis). Import settings: `loadMode` (`Decompress`: the
  whole sound decoded in memory, for short effects; `Stream`: decoded while
  playing, for music and long ambience), `forceMono`. In a built game clips
  stay compressed in the package and are read from it through memory.
  **[done]**
- **`AudioSource`** (a component on a node): `clip`, `volume` (0..1),
  `pitch`, `loop`, `playOnStart`, `bus`, `priority`, `spatial` (0 a flat
  sound, 1 a sound in space, between for a blend), `minDistance` and
  `maxDistance`, `rolloff` (inverse, linear, exponential),
  `dopplerFactor`, a cone (inner and outer angle, outer volume).
  Its position and velocity come from its node every frame, in
  `systems.lateUpdate` after scripts moved things. **[done]**, `bus` in
  AU.4
- **`AudioListener`** (on a node, usually the main camera): the first
  active one is used; without one the main camera is the listener. A new
  scene has one on its camera. **[done]**
- **One-shot sounds**: `audio().playOneShot(clip, position, bus, volume)`
  for shots and footsteps without a component; the voice lives until the
  sound ends. **[done]**, `bus` in AU.4
- **Voices**: at most `maxVoices` sound at once (Audio section); above it
  the voices of the lowest priority and the quietest at the listener are
  made virtual: they keep their position in time and come back when there
  is room, so a long ambience does not restart. **[done]**
- **Buses**: the Audio section of the project settings holds a tree of
  buses with `Master` at the root and `Music`, `Effects`, `Voice`,
  `Interface` under it by default (miniaudio sound groups). A bus has a
  volume (0..1, shown also in decibels), mute, `pausedWithGame` (on for
  game buses, off for `Interface`, so menu sounds play during a pause) and
  a chain of effects: low-pass, high-pass, delay, reverb (Freeverb, public
  domain), and a limiter on `Master`, as nodes of the miniaudio node graph.
  **[done]**
- **The player's volumes** (the settings menu, see [game interface](ui.md))
  are set through `audio().setBusVolume(bus, value)` and kept in the user
  data folder; the project values are the defaults. **[done]**
- **A changed output device** (headphones plugged in or out) moves the
  output to the new default device; sounds keep playing. miniaudio does
  it by itself for the default device: on Windows it reroutes the WASAPI
  stream, on Linux the sound server moves it. **[done]**
- **Events**: `AudioSource.onFinished` (see [events](events.md)). **[done]**

## Sound in a world [done]

What makes sound real beyond volume by distance: a sound behind a wall is
muffled, a far one loses its highs and comes late, a cave echoes, a sound
comes around a corner through a door, and headphones tell above from
below. This is acoustics, and it is a ready library, not engine code of
its own: **Steam Audio** (Valve, Apache 2.0, open source, with a
miniaudio integration), the same for every source and switchable per
source and in the project.

- **Binaural sound (HRTF)**: with headphones a sound is placed in all
  directions, above, below and behind, not only left and right; with
  speakers the usual panning. A player choice (headphones or speakers),
  on by default for headphones. **[done]**
- **Distance**: besides the rolloff, air absorbs high frequencies by
  distance (three bands, by Steam Audio's air model), so a far shot is a
  dull thud; an optional delay by the speed of sound (343 m/s, a switch
  per source) for thunder and far explosions; doppler from velocities.
  The rolloff may also be a `Curve` of the source. **[done]**
- **Occlusion and transmission**: rays from the source to the listener
  through the physics world (the same colliders, by the
  `occlusionLayers` mask) decide how much of the source is blocked; several rays over the
  source's radius give a soft edge when it goes behind a corner. What gets
  through a wall depends on its material: the physics material gets
  acoustic fields (absorption and transmission in three bands, presets
  `Wood`, `Stone`, `Glass`, `Metal`, `Fabric`, `Earth`), so a voice
  through a wooden wall is muffled and through stone almost gone. One
  source of truth: a surface has one material for physics and sound.
  **[done]**
- **Reflections and reverb from the geometry**: early reflections and the
  reverb tail are computed from the scene around the listener (static
  colliders on `occlusionLayers` with their physics materials, sent to
  Steam Audio as a scene when they change), on a worker thread, a few times a second, and applied
  by convolution: a small wooden room sounds dry and close, a stone hall
  rings, a canyon gives an echo, with no zones placed by hand. For speed a
  scene can bake them into probes in the editor (`AcousticProbes`: a grid of
  points on the floor of a box; the listener in the box takes the nearest)
  instead of computing them live. **[done]**
- **Reverb zones by hand** for full control or a stylised sound:
  `ReverbZone` (a shape with a blend distance, a priority, a weight and a
  preset: how much of the computed reverb stays, the level, decay and
  damping of its tail, the room size, the level, delay and feedback of an
  echo) on top of or instead of the computed reverb, blended by priority
  and weight; a source has a reverb send level. **[done]**
- **Propagation around obstacles**: a sound in another room comes through
  the door, not through the wall: paths found over baked probes (Steam
  Audio pathing) give the direction and the muffling of the indirect
  sound. Baked in the editor with the probes; without a bake only direct
  occlusion works. **[done]**
- **Cost under control**: the acoustics of a source are recomputed at a
  rate by its priority and distance, a budget of rays per frame (Audio
  section), and far or quiet sources fall back to distance only.
  Everything has a switch: the project can turn off reflections or
  pathing for weak machines, and a player choice ("Sound of places" in the
  settings menu) turns both off. **[done]**
- **Ambience**: an `AmbientZone` plays a looped bed of sound inside a shape
  with a blend distance (wind in a field, a stream, crickets at night),
  crossfading between zones as the listener walks; a zone of a higher
  priority covers lower ones (from a forest into a house). **[done]**

## From code [done]

Every property is set in the inspector and from code with one setter; on
top of it: `play()`, `stop()`, `pause()`, `resume()`, `isPlaying()`,
`time()` and `seek(seconds)` of a source; `playOneShot`; bus volumes,
mute and effect parameters by name (a low-pass under water, a reverb in a
cave), all through `audio()` of a script.

## Where the engine ends and the game begins

The engine plays, places in space, mixes, limits voices and keeps the
player's volumes. The game decides which sound plays when, the music of
each place and its transitions, and which buses its settings menu shows.
For what nearly every game does the engine also has optional ready
components (below): sounds of hits and footsteps by surface; a game that
wants its own takes the same primitives in a script.

## Ready components [done]

Two components to put on a node and run; they use only what a script has
too (`Collision::impulse`, physics materials, `playOneShot`), so a game
may replace them with its own.

- **`SurfaceSound`**, a record shared by both: a physics material and the
  clips heard on it. A list of them picks the clips by the material of the
  surface (the material of its collider, or the default of the Physics
  section, as physics and acoustics take it); a surface not in the list
  plays the component's own `clips`. One clip of a list is chosen at
  random, not the same twice in a row.
- **`ImpactSound`** (on a node with a `RigidBody`): a one-shot sound when
  its body starts touching something, at the first contact point.
  `clips`, `surfaces` (by the material of the other collider: a crate on
  stone and on grass), `bus` (`Effects`), `volume`, `minImpulse` (below it
  silence, so resting and sliding contacts do not tap), `fullImpulse` (at
  and above it full volume, between the volume rises with the impulse),
  `pitchVariation` (a random share up or down per sound), `cooldown`
  (seconds between two sounds of the body, so a bounce does not rattle)
  and `spatial` (how the sound behaves in space, as a source's).
- **`FootstepSounds`** (on a `Node3D`, usually a player or a character):
  a step every `stride` metres walked on the ground. The ground and its
  material come from a ray down from the node (`groundLayers`,
  `groundDistance`); with a `CharacterController` on the node whether it
  stands comes from the controller. `clips`, `surfaces`, `bus`, `volume`,
  `pitchVariation`, `spatial`; a landing after a fall plays a step at
  `landingVolume`. With `feet` (the foot bones of a model) a step sounds
  when a foot comes down instead, in time with the animation: the height
  of each foot over the ground under it (on stairs too) is counted from
  the lowest it stood at; a foot rises 4 cm above it and comes back within
  2 cm, the gap keeps a trembling foot from sounding.
- **From code**: every property has a setter; `ImpactSound::play(impulse,
  point, material)` and `FootstepSounds::step()` play one now (a door, a
  step on an animation event); `lastClip()` tells what played last.

## Editor [done]

- The inspector of an `AudioClip` shows its length, channels, rate and a
  waveform, with a play button. **[done]**
- The selected source draws its `minDistance` and `maxDistance` spheres
  and its cone. **[done]**
- The Audio section shows the bus tree with volumes and effect chains;
  fields of clips take drops from Files, fields of buses pick from the
  buses of the project. **[done]**

## Phases (a commit per phase)

### AU.1 The audio engine [done]

- miniaudio 0.11.26 in the build (its implementation in
  `audio/Miniaudio.cpp`, its license in the game's `licenses.txt`);
  `AudioRuntime` in `EngineServices` (one per program, shared with the
  Play copy, started on first use; the application asks for the output
  device, tests and runs without a window read the frames by hand, a
  missing device falls back to that with one message); `AudioWorld` per
  scene, audible only while the scene plays; the editor's "Play without
  sound" button beside Play, Pause and Stop, kept in the editor settings.
  stb_vorbis comes with the clips (AU.2).
- Tests: the runtime starts on first use and reads silence without a
  device; a mute chosen before the start holds; the Play copy shares the
  runtime; a scene is audible only while playing.

### AU.2 Clips [done]

- The `AudioClip` resource (`AudioClipData`, kind `audioClip`, a
  `Ref<AudioClipAsset>` field) and the engine loader `AudioClipLoader` for
  the four formats (stb_vorbis is built together with miniaudio, its
  license is in the game's `licenses.txt`). The file is decoded whole on
  load, with `Stream` too: a broken file is a resource error rather than
  silence in the middle of the game, and the length is known exactly;
  `Decompress` keeps the frames, `Stream` the file as it is. The rate stays
  the file's, miniaudio brings it to the device rate while playing.
  `AudioClipReader` reads the frames the same way for any `loadMode` and
  is the miniaudio data source for AU.3. A clip goes into the package as
  its compressed file with its import settings (it has no cooked form),
  and the game reads it with the same loader.
- Tests: each format decodes to the expected length and channel count; a
  streamed clip and a decompressed one give the same samples; a broken
  file is a resource error.

### AU.3 Sources, the listener, one-shots [done]

- `AudioSource`, `AudioListener`, spatial parameters from nodes, one-shots,
  voice limits with virtual voices, `onFinished`.
- How it is made: the engine computes the space itself (`spatialize` in
  `audio/AudioSpatial`: the gain by distance and cone, the pan by the
  direction in the listener's space, the doppler pitch from the
  velocities of the node and the listener), and a voice (`AudioVoice`, a
  `ma_sound` over its `AudioClipReader` without miniaudio's spatializer)
  only applies the volume, pan and pitch. So `spatial` blends a flat sound
  with a spatial one in a straight line, and the binaural stage of AU.5
  replaces only the pan. The fields of `SpatialSound` are separate
  properties of the source, kept and clamped as one record; one-shots
  take the same record. A virtual voice stops its `ma_sound` and counts
  its own clock by game time and pitch; when it comes back it seeks to
  where it would be (wrapped for a loop) or finishes. A paused game (time
  scale 0) holds every voice in place; the editor's Pause stops the whole
  runtime (`AudioRuntime::setPaused`), because a paused scene is not
  advanced. The Audio section of the project settings appears here with
  `maxVoices` (32); the buses come in AU.4.
- Tests (reading frames from the null device): a source to the right of
  the listener is louder in the right channel; past `maxDistance` it is
  silent with linear rolloff; `pitch` 2 halves the length; the
  lowest-priority voice goes virtual over the limit and resumes at the
  right time; `onFinished` once; a scene destroyed while playing frees
  its sounds (asan).

### AU.4 Buses and effects [done]

- The Audio section with the bus tree, volumes, mute, `pausedWithGame`,
  effect chains, the limiter; `setBusVolume` with the user storage.
- How it is made: the buses are a list of `AudioBus` records in the Audio
  section (a name, a parent, volume, mute, `pausedWithGame` and a list of
  `AudioEffect` records whose fields are shown by their type). An
  `AudioMixer` per audio runtime keeps a sound group per bus and a chain
  of effect nodes (`AudioEffectNode`) from the group to the parent bus,
  from `Master` to the output; `apply` keeps the groups of the same
  names (their sounds go on), creates and removes the others, changes
  effect parameters live and rebuilds a chain only when its effects are
  different (or a delay changes its length). A parent that is missing,
  empty or in a circle means `Master`. The groups have no pitch and no
  spatializer: they add no resampler latency. Low-pass, high-pass and
  delay are miniaudio nodes, the reverb is the reverb node of the
  miniaudio extras (verblib, Freeverb, MIT-0 or public domain), the
  limiter is a node of the engine (a peak over the ceiling lowers the
  gain at once, the gain comes back in `release` seconds).
- Each frame `AudioWorld` gives the mixer the buses of the section with
  the player's volumes (`AudioChoice` in `EngineServices`, kept in the
  `audio` section of the player's settings file) and what code changed
  until the end of the scene: `setBusMuted`, `setBusEffect`. A voice is
  created in the group of its bus and moves when the bus of its source
  changes or the group is created anew (`AudioMixer::revision`). A paused
  game holds only the voices of buses with `pausedWithGame`. A source has
  `bus` (`Effects` by default), `playOneShot` takes a bus too. The ready
  `SettingsMenu` gets a row per bus with a volume slider.
- Tests: a bus at 0.5 halves the amplitude of its sounds; muting `Master`
  silences all; a pause stops `Effects` and not `Interface`; a low-pass
  cuts a high tone; the player's volume survives a restart.

### AU.5 Spatial sound with Steam Audio [done]

- Steam Audio in the build, HRTF with the player choice, air absorption by
  distance, the delay by the speed of sound, the rolloff curve.
- How it is made: the release libraries of Steam Audio 4.8.1
  (`cmake/SteamAudio.cmake`): the archive is downloaded once into
  `YQLORA_DEPS_CACHE` (`.deps` of the repository, outside git) and checked
  by its hash; only the headers, the Linux and Windows library and the
  licenses are kept. The library goes next to the programs and into the
  built game; the engine library finds it by its own `$ORIGIN`. Its
  license and the licenses of its libraries (Intel IPP among them, binary
  only, free for commercial games) are in `licenses.txt`.
- `Acoustics` (one per audio runtime) holds the Steam Audio context and
  the default HRTF and computes the air for a distance; if it does not
  start, sounds are panned as in AU.3. Each voice gets an
  `AudioSpatialNode` between its sound and its bus: the air (the direct
  effect, three bands), the delay line by the speed of sound (up to 3 s,
  sliding without clicks when the distance changes), then the binaural
  effect or the panning effect for speakers, blended with the original
  sound by `spatial`. Steam Audio works in frames of 256 samples, so the
  node keeps one frame of latency (about 5 ms). `placeVoice` gives a
  voice its volume, pitch and these parameters from the listener frame
  (`AudioListenerFrame`), the same for sources and one-shots.
- The source has `airAbsorption` (on), `speedOfSoundDelay` (off) and the
  `Custom` rolloff with `rolloffCurve` (time - metres, value - the share of
  loudness). The Audio section has `binaural` (on); the player's choice
  of headphones or speakers is in `AudioChoice` and in the ready
  `SettingsMenu` (`headphones`).
- Tests (frames from the null device): a source above the listener differs
  from one below with HRTF and not with panning; the high band of a far
  source is quieter than of a near one at the same loudness; with the
  delay on, a source 343 m away starts one second late.

### AU.6 Occlusion and transmission [done]

- Rays through the physics world by the `occlusionLayers` mask, soft edges, the
  acoustic fields and presets of physics materials, rates and the ray
  budget.
- Tests: a wall between the source and the listener lowers the high band;
  a `Stone` wall lets less through than `Wood`; a source half behind a
  corner is between open and closed; the ray budget is never exceeded.
- How it is made: `traceAcousticPath` casts 9 rays from the listener
  through the physics world (`occlusionLayers` of the Audio section, no
  triggers): to the centre of the source and around its
  `occlusionRadius`. The share of open rays is the occlusion; the
  transmission is the product of the walls on the centre ray (or on the
  first blocked edge ray when the centre is open) by the acoustic values
  of their physics materials (`acousticMaterialOf`, the Steam Audio
  material table: `Stone` is their rock, `Fabric` carpet, `Earth`
  gravel). The bodies of the source node and its parents, of the
  listener node and its parents and of `AudioListener::ignore` (the
  player body behind a third-person camera) do not block.
- `AudioWorld` keeps a path per voice: each frame it traces the sounds
  that waited longest, weighted by priority and nearness, new ones
  first, while `acousticRaysPerFrame` (256 by default) allows; a new path
  is heard at once, later ones are smoothed in a fraction of a second.
  The voice node applies them as the occlusion and the frequency
  dependent transmission of the Steam Audio direct effect. Switches: the
  source's `occlusion`, the project's `occlusion`.

### AU.7 Reflections, reverb and zones

Split into four parts, a commit each.

#### AU.7a The reverb from the geometry [done]

- The acoustic scene from static geometry, the reverb around the
  listener on a worker thread, the reverb send.
- Tests: no tail outdoors; the reverb tail in a large stone box is longer
  than in a small one; a box of `Fabric` rings shorter than one of
  `Stone`.
- How it is made: the geometry is the triangles of the static bodies of
  the physics world (`PhysicsWorld::forEachStaticTriangle`, Jolt gives the
  triangles of any shape) on `occlusionLayers`, each with the material of
  its collider, so a surface has one shape and one material for physics
  and sound; `staticGeometryRevision` tells when to build the Steam Audio
  scene again, at most once a second. A static body that is moved (a door
  on a hinge, an animation, a script) leaves that scene after its first
  move for its own moving mesh (`forEachMovedStatic`, the triangles in the
  body's axes from `forEachBodyTriangle`): the worker builds its sub-scene
  once and then only moves its instance, the world is not rebuilt because
  of a door. A terrain (height fields) goes into it
  as a grid with the step `kAcousticTerrainCell` (4 m): hills muffle and
  reflect the same, with hundreds of times fewer triangles.
  `AcousticSimulation` (one per playing scene, made with its first sound)
  collects the triangles on the main thread (`collectAcousticMesh`) and its
  worker thread builds the Steam Audio scene from them, so the frame does
  not wait for it; the same thread runs the
  Steam Audio simulator four times a second with one source at the
  listener: the reverb is listener-centric, one for all sounds, the
  cheapest kind Steam Audio offers. The reverb is hybrid: the first second
  is convolution with the simulated response (first order ambisonics),
  the rest of the tail is a parametric reverb by the simulated decay
  times, so a large stone hall rings past what the limited bounces reach.
  `AudioReverbNode` sums the sends of the voices (the second output of
  each spatial node: the sound times `spatial` times the source's
  `reverbSend`), applies the reverb and decodes it with HRTF or for
  speakers by the listener's turn into `Master`; the tail plays on after
  the sounds stop. The Audio section has `reflections` (on);
  `simulateReflectionsNow` computes it at once (tests, a level load).

#### AU.7b Reverb zones by hand [done]

- `ReverbZone` on top of or instead of the computed reverb, blended by
  distance and priority.
- Tests: a reverb zone blends by its distance; the higher priority wins;
  a zone rings outdoors; `computed` 0 replaces the computed reverb; the
  echo repeats the sound after its delay.
- How it is made: the shape is a `ZoneShape` (`Global`, `Box`, `Sphere`
  in the axes of the node, a `blendDistance` outside it, the weight falls
  linearly to 0 over it), shared by every kind of zone. `AudioWorld` blends
  the zones at the listener each frame (`zoneReverb()`): from no zone
  (`computed` 1, levels 0) the zones lie in ascending priority; the levels
  (`computed`, `level`, `echoLevel`) move toward a zone by its weight, the
  character (`decay`, `damping`, `roomSize`, `echoDelay`, `echoFeedback`)
  by its share of the weight laid so far, so a single zone at half weight
  is half as loud with its own character. `AudioReverbNode` scales the
  input of the computed reverb by `computed`; the zone tail is the
  parametric reverb of Steam Audio (decay times of three bands: `decay`
  for the low and middle, shortened by `damping` for the high) after a
  delay of the way to the walls and back (`roomSize`), in the same
  ambisonics, so it is decoded with HRTF by the listener's turn; the echo
  is a feedback delay line added without direction. Levels and delays
  move over a frame of audio, the delay lines read between samples, so
  walking between zones has no clicks. The reverb node exists with the
  first sound even with `reflections` off: zones work without the
  computed reverb.
#### AU.7c Ambience [done]

- `AmbientZone`: a looped bed inside a shape with a blend distance,
  crossfading between zones.
- Tests: an ambient zone fades in as the listener enters and out as it
  leaves; a zone of a higher priority covers a lower one; zones of one
  priority sound together.
- How it is made: the zone is data (a `ZoneShape`, `clip`, `volume`,
  `bus`, `priority`, `weight`); `AudioWorld` keeps a voice per zone. Each
  frame the zones go from the higher priority to the lower: a zone takes
  its weight at the listener (`weight` by the shape) from what the higher
  ones left open, zones of one priority sound together and close the
  lower ones by the heaviest of them. The volume moves toward the target
  over half a second at most, so entering a zone without an edge or
  turning one on does not jump. The bed is flat (no distance, direction,
  walls or reverb send: it is recorded with its place); its voice is made
  when the zone is first heard, paused while it is silent and counted in
  the voice limit. `ambientVolume(zone)` tells what sounds now.

#### AU.7d Baked probes [done]

- Baking the reflections into probes in the editor; the listener takes
  the nearest probe instead of the live simulation.
- Tests: a baked scene sounds as the live one at a probe; outside the box
  of the probes the live simulation runs; the editor writes the probes
  next to the scene as one edit that can be undone, a new bake rewrites
  the same file; a cancelled bake writes nothing.
- How it is made: `AcousticProbes` (on a node) is a box in the axes of the
  node, a `spacing` and a `height` (the ears above the floor) and `data`,
  a `.yprobes` file (a mark, the format version 1, the number of probes
  and the probe batch as Steam Audio saves it). The bake
  (`bakeAcousticProbes`) builds the same acoustic scene from the static
  colliders as the live reverb (`buildAcousticScene`, one code for both),
  places the probes with Steam Audio's uniform floor generation and bakes
  the listener-centric reverb with the same rays, bounces and length as
  the live one, keeping the part played by convolution; Steam Audio
  stores energy fields, so a probe takes a few kilobytes. In the editor
  the inspector of the component has a bake button: the geometry is taken
  at once, the bake runs on its own thread with a progress bar and a
  cancel button, then the file is written next to the scene
  (`<scene> Acoustics.yprobes`, or the file the component already has) and
  set into `data` as one edit. In the game, while the listener is in the
  box of probes with data, the reverb thread adds their batch to the
  simulator and takes the reverb from them (`reverbBaked()`), otherwise it
  traces rays as before. After walls change the probes are baked again.
### AU.8 Propagation around obstacles [done]

- Baking pathing probes in the editor, indirect paths for sources, the
  project and player switches of quality.
- Tests: a source in a room behind a wall with a door is heard from the
  direction of the door; closing the door (its collider enabled) muffles
  it to the sound through the wall alone; with pathing off only direct
  occlusion applies; the player's "Sound of places" off acts the same and
  is kept in the player's settings.
- How it is made: the probes of `AcousticProbes` carry two layers: the
  reverb and the paths between probes that see each other (Steam Audio
  path bake, visibility by spheres of `kPathVisRadius` around the probes).
  The probes are placed in the middle of grid cells (the grid box is a
  step narrower than the component's box) and the ones inside colliders
  are dropped before the bake (`dropProbesInside`, a physics query on the
  main thread): Steam Audio places probes inside thick walls and on the
  seams of level boxes, and such a probe sees both sides of a wall. The
  live simulation is `AcousticSimulation`: one simulator, one scene and
  one thread for the reverb around the listener and the paths of every
  sound in the world (a Steam Audio source per voice, added and removed
  by the thread between runs; `AudioWorld::traceAround`). Baked paths are
  validated against the current scene and searched again when blocked,
  so a door closed after the bake cuts its path; the scene is rebuilt at
  most once a second, at once in `simulateReflectionsNow`. The scenes use
  Embree when it starts (it is more exact on the seams of boxes and
  faster), else Steam Audio's own ray tracer. A path found carries three
  bands and first order directions in the axes of the world
  (`AroundPath` in `AcousticPath`, smoothed with the occlusion); the
  voice's spatial node renders it with the Steam Audio path effect (HRTF
  or panning by the listener's turn) on top of the occluded direct sound.
  Without a path Steam Audio reports bands of 1 and no directions: that is
  read as no path. Switches: the Audio section's `pathing`; the player's
  `AudioChoice::acoustics` turns off the reflections and the paths.

### AU.9 Editor [done]

Split into three parts, a commit each.

#### AU.9a The clip inspector [done]

- Length, channels, rate, the waveform with a listen button, the import
  settings (load mode, mono).
- Tests (logic without the interface): the waveform of a known clip; a
  streamed clip has the same waveform as a decompressed one; the preview
  plays one clip at a time.
- How it is made: `audioWaveform` reads the clip with `AudioClipReader`
  (so a streamed clip is decoded the same way it plays) into columns of
  the lowest and highest sample of all channels; the inspector computes a
  column per pixel once per revision of the clip and width, and draws the
  playhead while listening. `AudioPreview` of the editor session plays one
  clip flat, past the buses and the scene, also without Play; a new play
  stops the previous one. The import settings are applied as for textures
  (the `.meta` and a reload).

#### AU.9b Gizmos [done]

- The selected source draws its `minDistance` and `maxDistance` spheres
  and its cone; reverb and ambient zones their shape and the blend edge;
  acoustic probes their box.
- Tests (logic without the interface): the gizmo of a source reaches its
  `maxDistance` and draws a cone only when it is narrower than a sphere;
  the gizmo of a zone draws its shape and the blend edge in metres.
- How it is made: `spatialSoundLines`, `zoneShapeLines` and
  `probeBoxLines` build the lines in the axes of the node with the
  builders of debug drawing; `AudioGizmo` draws them for the components of
  the selected node in the `audioGizmo` colour of the theme. The spheres
  of a source are in metres (the node's matrix without its scale); the
  cone rims lie at `minDistance` along `-Z`; a zone is scaled by its node,
  its blend edge stays in metres.

#### AU.9c The bus tree [done]

- The Audio section shows the buses as a tree by their parents, with
  volumes in decibels, mute and effect chains.
- Tests (logic without the interface): decibels and volume convert both
  ways; the tree of the default buses and of buses with a loop of parents;
  a change of a bus volume is one edit of the settings file.
- How it is made: volumes stay a factor 0..1 in files and code;
  `volumeToDecibels` and `decibelsToVolume` (`Decibels.hpp`, 0 dB the top,
  `kMinDecibels` and below - silence) convert them, and the
  `PropertyHint::Volume` of a property (bus, source, ambient zone, levels
  of a reverb zone) makes the editor show a slider in decibels. The rule
  of a bus parent is one function, `audioBusParent`, used by the mixer and
  by `audioBusTree` of the editor. The Audio section hides the `buses`
  list from its table and draws the tree: a row per bus with its loudness
  in decibels, an open bus shows all its fields and effects, add and
  remove buttons; each change is one edit of the section
  (`setAudioBuses`). Bus fields (`PropertyHint::AudioBusName`: the bus of
  a source and of an ambient zone, the parent of a bus) pick from the
  buses of the project.

### AU.10 Documents [done]

This file, scene (audio components), physics (acoustic fields of physics
materials), project settings (Audio), scripting (`audio()`), the guide
"Sound and music" with a cave, a house and a forest, README.

### AU.11 Hits and footsteps [done]

- `SurfaceSound`, `ImpactSound`, `FootstepSounds` as above, on the Audio
  shelf, with descriptions of their fields.
- Tests: a crate dropped on the floor plays one sound, louder from higher;
  a resting crate and a hit below `minImpulse` play none; `cooldown` keeps
  a bounce to one sound; the material of the floor picks its clips and an
  unknown one the component's own; a clip is not repeated twice in a row;
  walking ten strides plays ten steps, standing and flying none; a step on
  stone plays the stone clip; a landing plays one step.
- How it is made: the material of a collider is one rule of physics,
  `colliderMaterial` (`PhysicsSettings.hpp`), taken by these components
  and by occlusion. `ClipChooser` (`SurfaceSound.hpp`) draws from the
  engine's `Random`, seeded by the node, so two equal crates do not sound
  in step, and moves a repeat to one of the others. A one-shot sound got a
  `pitch`. The volume of a hit rises in decibels from
  `kQuietestImpactDecibels` at `minImpulse` to 0 dB at `fullImpulse`, so it
  grows evenly to the ear. `FootstepSounds` casts its ray from half a metre
  above the node (a node at the feet stands on the ground), ignoring the
  node's own bodies; walking is the move along the ground less the speed
  of the platform under a `CharacterController`, and at most one step
  sounds per frame, so a teleport does not pour steps. The fields of
  `SpatialSound` are one list for every component that has them
  (`addSpatialProperties` in `AudioTypes.cpp`), with shared descriptions
  `help.SpatialSound.*`.

### AU.12 The sound corner of the showcase [done]

A scene "Sound glade" of the showcase, through a portal from the village,
with a sign by every place telling what to listen to and what happens:

- a source to walk around (distance, its spheres, a speaker cone, above
  and below in headphones), a humming ball flying in a circle (doppler);
  far thunder after its flash (the speed of sound, air absorption) goes
  with the rain of the cave scene;
- a forest bed over the glade and a stream with a soft edge;
- a wooden house: a radio behind the wall is muffled, through the door it
  is clear, a stone and a glass wall beside it for comparison; inside a
  dry small room and its own bed covering the forest;
- a stone cave: a long reverb from its rock, a zone with an echo and a
  clap to hear it, baked probes, a bell in a side tunnel heard through
  the opening;
- footsteps by surface (grass, wood, stone) and a stack of crates to push
  (`ImpactSound`);
- a pond: under water the `Effects` and `Music` buses get a low-pass from
  a script, with a splash on the way in and out;
- a crowd of tones over `maxVoices`: quiet ones wait and come back;
- the sounds made by `tools/generate_showcase_sounds.py`; the pause menu
  has the volumes, headphones and "Sound of places".
- How it is made: the generator writes the scene `Glade` and bakes the
  probes of its cave itself (`Glade.yprobes`), the same way the editor
  does; the project's Audio section has a switched-off `LowPass` on
  `Effects` and `Music` that the script `Underwater` turns on; `Thunder`
  flashes the sun and plays a one-shot far away with the delay of the speed
  of sound. Every player of the showcase has `FootstepSounds` and the crate
  prefab an `ImpactSound`. A test plays the glade: the bell and the forest
  sound, a dropped crate hits loud, the pool turns the filters on, the
  reverb in the cave comes from the probes.
