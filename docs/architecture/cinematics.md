# Cutscenes and the timeline

[Русская версия](cinematics.ru.md)

Scenes played by time: camera shots, animations of characters, sounds,
subtitles and events on one timeline, for cutscenes, scripted moments in
a level and trailers.

Status marks: see [README](README.md).

## Decisions [planned, after the MVP]

After animation (it plays animations and reuses the Animation panel's time
line) and audio.

- **A timeline is a resource of tracks over time**, `.ytimeline`, with no
  scene in it: tracks bind to nodes by a path from the player's node, as
  animation tracks do, so one cutscene fits any copy of the scene part it
  was made for, and a binding can be replaced from code (the same scene
  with another hero).
- **Track kinds are records in a registry**, like particle modules: a
  track kind is a record of a clip and a function that applies a clip at a
  time. The engine gives `Animation` (clips of `.yanim` on an
  `AnimationPlayer`, with blending where clips overlap), `Camera` (shots:
  which `CameraRig` is live, cuts and blends through the `CameraDirector`),
  `Audio` (clips on a source or one-shots, after audio), `Activation`
  (a node is active during the clip), `Event` (a method called at a time,
  as animation events), `Subtitles` (lines by translation keys, see
  [accessibility](accessibility.md)), `TimeScale` (slow motion), `Property`
  (any registered property by a curve). A game adds its own kinds.
- **`TimelinePlayer`** on a node: `timeline`, `playOnStart`, `wrap`
  (`Hold`, `Loop`, `None`), `speed`, bindings; `play`, `pause`, `stop`,
  `seek`, `skip` (jumps to the end and applies the final state of every
  track, so skipping a cutscene leaves the world as watching it would).
  Events `onStarted`, `onFinished`, `onSkipped`.
- **While a cutscene plays** an optional input context of the player
  blocks the gameplay actions and gives `Skip` (hold to skip, with a ring
  on the screen); the game decides whether a cutscene can be skipped.
- **Time**: on game time by default (a pause stops it), or unscaled; the
  `TimeScale` track changes the game's time scale and puts it back.
- **Editing in a Timeline panel** beside the Animation panel, on the same
  time line logic (zoom, snapping, selection, commands in the history):
  tracks as rows, clips as blocks to move, trim and blend; scrubbing
  previews in the scene view and restores the scene after, as animation
  preview does.

## Where the engine ends and the game begins

The engine plays timelines and gives the track kinds and the panel. What
a cutscene shows, when it starts (a trigger, a script) and whether it can
be skipped is the game.

## From code

- `TimelinePlayer`: every property, `play`, `pause`, `stop`, `seek`,
  `skip`, `time()`, `bind(trackPath, node)`.
- A game's track kind: a clip record and `apply(TrackContext&, clip,
  localTime, weight)`, registered with `registry.registerTimelineTrack<T>()`.

## Phases (a commit per phase)

### TL.1 Resource and player

- `.ytimeline` loader and writer, track kinds in a registry, bindings by
  path, `TimelinePlayer`, `TimelineSystem`, `Activation`, `Event`,
  `Property`, `TimeScale`, skipping.
- Tests: a property track gives its curve's value at a time; an activation
  clip turns its node on and off at its edges; an event jumped over in one
  frame is called once; `skip` leaves every track in its final state;
  `TimeScale` restores the time scale after its clip; a missing binding
  skips its track with one message.

### TL.2 Animation, camera and audio tracks

- `Animation` with blending of overlapping clips, `Camera` with cuts and
  blends through the director, `Audio`, `Subtitles`, the skip context.
- Tests: two overlapping animation clips blend by their overlap; a camera
  clip makes its rig live and the director blends to it; an audio clip
  starts at its time and stops at its end; holding `Skip` skips.

### TL.3 Timeline panel

- The panel on the shared time line logic, clips moved, trimmed and
  blended with undo, preview with restoring, "Create > Timeline".
- Tests (logic without the interface): moving and trimming a clip is
  undone; snapping to other clips' edges; after preview the scene is
  unchanged.

### TL.4 Documents

This file (marks [done]), animation (the shared time line), scene (the
component), the guide "A cutscene", README.
