# Video

[Русская версия](video.ru.md)

Playing video files: intros, cutscenes rendered offline, video on a
screen in the world or in the interface.

Status marks: see [README](README.md).

## Decisions [planned, after the MVP]

After audio (the sound of a video goes through the buses).

- **WebM: VP9 video and Opus sound**, decoded by libvpx, libwebm and
  libopus (BSD): free of patent fees and licenses that would bind a game,
  unlike H.264 through FFmpeg. AV1 through dav1d (BSD) can come later
  behind the same resource. A video is not cooked: the file goes into the
  package as it is and is read by streaming, not loaded whole.
- **Decoding off the main thread**: a worker decodes frames ahead into a
  small queue; the main thread uploads the planes of the frame due by the
  clock (Y, U, V as three textures) and a shader turns them into RGB.
  The sound is decoded on the same worker and fed to an audio source, and
  the video clock follows the audio clock, so lips stay in sync.
- **`VideoPlayer`** component: `video`, `loop`, `playOnStart`, `volume`,
  the audio bus, and where the picture goes: a texture other parts use by
  reference (a material's texture slot on a TV screen in the world, an
  `Image` control of the interface) or the whole screen. `play`, `pause`,
  `stop`, `seek`, `time()`, `length()`, events `onFinished`.
- **A full screen video** (an intro) is a `VideoPlayer` with the screen
  target and an input context with `Skip`, as cutscenes have.
- **Import** checks the file (codecs, size, frame rate) and shows them in
  the inspector; other formats are refused with a message telling how to
  convert them.

## Where the engine ends and the game begins

The engine plays videos onto textures and the screen. Which videos a game
has and when they play is the game.

## From code

- `VideoPlayer`: every property and method above; `texture()` for a
  game's own use.

## Phases (a commit per phase)

### VD.1 Decoding

- The libraries in the build, the video resource (streamed), the worker
  decoder with its queue, YUV textures and the conversion shader.
- Tests: a short test video decodes the number of frames its header says;
  a frame of a test pattern converts to the expected colours (on OpenGL);
  seeking lands on the nearest key frame before the time.

### VD.2 Player and sound

- `VideoPlayer`, targets (a texture by reference, the screen), the sound
  through a source and a bus, the clock following the audio.
- Tests: after one second of play the shown frame is the one at one
  second; pausing stops both picture and sound; `onFinished` fires once;
  the texture of a player is used by a material.

### VD.3 Editor and documents

- Import with the checks, a preview in the inspector, the skip context;
  this file (marks [done]), resources (the video resource), the guide
  "An intro video", README.
- Tests: a file with an unsupported codec is refused with a message.
