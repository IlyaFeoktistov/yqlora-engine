# Sound and music

[Русская версия](audio.ru.md)

Footsteps and shots placed in space, music and menu sounds, a forest that
rustles around the player, a house whose walls muffle the street, a cave
that echoes. Sound plays only in Play and in a built game; the edited
scene is silent. How it works inside is in the
[audio architecture](../architecture/audio.md).

Volumes are a factor from 0 to 1 in files and code; the editor shows them
in decibels: 0 dB is the clip as recorded, -6 dB about half as loud, the
left end of a slider is silence.

## 1. A sound in the world

1. Copy a sound into any folder of the project, for example
   `assets/sounds/`: WAV, FLAC, MP3 or Ogg Vorbis. Back in the editor it
   appears in Files as an audio clip.
2. Click the clip: the inspector shows its length, channels and rate, its
   waveform and a Listen button. `Load mode` is `Decompress` for short
   effects heard often and `Stream` for music and long ambience; `Mono`
   halves the memory of a sound that plays in the world anyway.
3. Add a `Node3D` and an `Audio source` to it (Add component, the Audio
   shelf). Drop the clip onto `clip`, turn on `loop`.
4. Press Play and walk around the node with the camera: the sound comes
   from it, gets quieter with distance and moves from ear to ear as you
   turn. The button next to Play plays without sound when you need
   silence.

The camera hears: a new scene has an `Audio listener` on its camera, and
without one the main camera listens. The source's `minDistance` (full
volume closer) and `maxDistance` (quieter no further) are drawn as two
spheres around the selected node; `rolloff` sets how the volume falls
between them, `Custom` by your own curve. A cone (`coneInnerAngle`,
`coneOuterAngle`, `coneOuterVolume`) makes a speaker or a mouth louder in
front, along `-Z` of the node.

With headphones a sound is heard above, below and behind, not only left
and right (`binaural` in Project Settings > Audio, a choice of the player in
the settings menu). Far sounds lose their highs (`airAbsorption`), and
`speedOfSoundDelay` makes thunder come after the flash.

## 2. Music and buses

Music is a source with `spatial` 0: it sounds the same wherever the
listener is. Put it on any node, `bus` is `Music`, `loop` on.

Every sound goes through a bus. Project Settings > Audio shows them as a
tree: `Master` at the root with a limiter, under it `Music`, `Effects`,
`Voice` and `Interface`. Open a bus to change its volume, mute it, add
effects (`LowPass`, `HighPass`, `Delay`, `Reverb`, `Limiter`) or set its
parent; Add bus makes a new one under `Master`. `pausedWithGame` stops a
bus while the game is paused: it is off for `Interface`, so menu clicks
still play. The `bus` field of a source picks from these buses.

## 3. Sounds from code

A source is played, stopped and sought from a script, and tells when it
ends:

```cpp
#pragma once

#include <yqlora/audio/AudioSource.hpp>
#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scripting/Script.hpp>

class Footsteps : public yqlora::Script {
public:
    YQLORA_SCRIPT(Footsteps)

    yqlora::Ref<yqlora::AudioClipAsset> step;  // drop a clip from Files here
    float interval = 0.45f;                    // seconds between steps

    YQLORA_FIELDS(
        field("step", &Footsteps::step),
        field("interval", &Footsteps::interval).range(0.05f, 2.0f)
    )

    void onUpdate(float deltaSeconds) override
    {
        m_wait -= deltaSeconds;
        if (m_wait <= 0.0f) {
            // A one-shot sound: no component, lives until it ends.
            audio().playOneShot(step, node3D().worldPosition(), yqlora::kEffectsBus, 0.8f);
            m_wait = interval;
        }
    }

private:
    float m_wait = 0.0f;
};
```

`audio().playOneShot` suits shots, steps and hits; a long sound that moves
or must be stopped is an `AudioSource`: `play()`, `stop()`, `pause()`,
`resume()`, `seek(seconds)`, `time()`, and `onFinished` when it ends.

Buses change from code too. The player's volumes go through
`audio().setBusVolume("Music", 0.5f)` and are kept between runs. Until the
scene ends `setBusMuted` mutes a bus and `setBusEffect` changes an effect
of its chain: add a `LowPass` to `Effects` in the Audio section with
`enabled` off, and under water turn it on:

```cpp
auto effect = audio().busEffect(yqlora::kEffectsBus, 0);
effect->enabled = true;
effect->cutoff = 600.0f;
audio().setBusEffect(yqlora::kEffectsBus, 0, *effect);
```

Hits and footsteps need no code at all:

- `Impact sound` next to a `RigidBody`: a crate that falls or is pushed
  sounds by the strength of the hit; quieter than `minImpulse` is silent,
  `fullImpulse` and harder is full volume, `cooldown` keeps a bounce to
  one sound.
- `Footstep sounds` on the player: a step every `stride` metres on the
  ground and a louder one on landing.
- Both pick their clips by the physics material of the surface:
  `surfaces` holds a material and its clips (grass, wood, stone), the rest
  play `clips`. A clip is chosen at random, never the same twice in a row,
  and `pitchVariation` makes each a little higher or lower.

## 4. A forest

An `Ambient zone` plays a looped bed of sound inside its shape: wind,
birds, a stream. Add one to a node, drop a clip onto `clip`:

- `shape` `Global` covers the whole scene: the forest everywhere;
- `Box` and `Sphere` cover their size, and `blendDistance` fades the bed
  in over that many metres as the listener walks in, so a stream grows
  louder as you come near.

The scene view draws the shape and its blend edge. Zones crossfade as the
listener walks; a zone of a higher `priority` covers lower ones, and its
`weight` says how much: 1 silences them.

## 5. A house

Walls muffle what is behind them by their material. Sound uses the same
colliders as physics, so a wall needs only its collider:

1. Build a house of static colliders (a blockout is fine).
2. Files > Create resource > Physics material, set `acoustic` to `Wood`
   and drop it onto the `material` of the walls. `Stone` lets almost
   nothing through, `Glass` much more; `Custom` has its own absorption,
   scattering and transmission in three bands.
3. Put a source outside and walk in: through the wall it is dull and
   quiet, through the open door it is clear again.

Inside, the walls also give the reverb: a small wooden room sounds dry
and close, a big stone hall rings. It is computed from the geometry around
the listener, with no zones placed by hand. Which layers block sound is
`occlusionLayers` in Project Settings > Audio; a source can turn it off
with its `occlusion`.

For the room tone of the house add a `Box` ambient zone around it with a
higher `priority` than the forest: inside, the forest is covered.

## 6. A cave

A cave of stone colliders echoes by itself. For full control, or a sound
that is not realistic, add a `Reverb zone`: inside its shape its `preset`
sets the tail (`level`, `decay`, `damping`, `roomSize`) and an echo
(`echoLevel`, `echoDelay`, `echoFeedback`); `computed` says how much of
the computed reverb stays, 0 for the zone alone. Zones blend by `priority`
and `weight` like ambient zones; `reverbSend` of a source says how much of
it goes into the reverb.

For a big level, bake the sound of places:

1. Add `Acoustic probes` to a node and set the box `size` around the cave;
   `spacing` is the distance between probes, `height` the height of the
   ears above the floor.
2. Press Bake sound in its inspector. The probes stand on the floor, the
   file goes next to the scene.

In the box the reverb comes from the nearest probes instead of being
computed live, and sounds go around obstacles: a sound in the next tunnel
comes through the opening, not through the rock. Bake again after
changing the walls.

## 7. The player's choices

The Settings menu template (Files > Create) has a volume slider per bus,
headphones or speakers, and "Sound of places", which turns the reverb and
the paths around obstacles off for weak machines. `volumeBuses` of its
`SettingsMenu` says which buses get a slider. The choices are kept
between runs.

## 8. Things to know

- At most `maxVoices` sounds play at once (Project Settings > Audio); the
  lowest `priority` and the quietest wait silently in time and come back
  when there is room, so a long ambience does not restart.
- Rays through walls are limited per frame by `acousticRaysPerFrame`.
  `occlusion`, `reflections` and `pathing` in the Audio section turn the
  acoustics off for the whole project.
- Only static colliders make the acoustic scene; a moving door muffles
  through its occlusion rays, but does not change the reverb.
- A bus that does not exist sends its sound to `Master`.
