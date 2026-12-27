# Post-processing

[Русская версия](post-processing.ru.md)

How a scene looks on screen: exposure, glow, fog, clouds, bounced light,
a cave darker than the street, a red flash on a hit, a cartoon or a pixel
look. How it works inside is in the
[post-processing architecture](../architecture/post-processing.md).

## 1. What is on from the start

A new scene already looks like a photograph: the camera picks its
exposure by the brightness of the frame and gets used to light like an
eye (`autoExposure`), bright places glow (`bloom`), edges are smoothed
over frames (`antialiasing`, TAA), creases and the ground under objects
are darker (`ambientOcclusion`), a moving camera smears (`motionBlur`) and
the air holds a thin haze that shows the shafts of the sun
(`volumetricFog`). Each effect has a switch and its own parameters; a
stylised game turns off what it does not need.

The defaults of a project are in "Project settings > Graphics >
Post-processing". The scene view shows the picture of the main camera;
the button with the aperture in its top right corner turns
post-processing off there (to look at the materials as they are).

## 2. The look of a camera

1. Select the camera. Its `Post-processing` in the inspector lists the
   effects as folds.
2. Open `Vignette` and tick the box beside `enabled`, then beside
   `intensity`. A ticked field replaces the value below it (the project
   settings); when you tick it, it starts from the value below, so the
   picture does not jump. Editing a field ticks it too.
3. A field without the tick is pale: it does not act, the value below is
   taken.

## 3. A darker cave

1. Right-click in the scene tree: "Create > Volume > Post-processing
   volume". The node appears where the scene view looks; its box and the
   fainter box of the blend edge are drawn when it is selected.
2. Set its `shape` to the size of the cave; `blendDistance` is how far
   outside the box the look fades out, so walking in is smooth.
3. In its `settings`: `autoExposure` - tick `compensation` and set -1 (a
   cave stays dark, the eye does not get fully used to it);
   `colorGrading` - tick `enabled` and `temperature`, set -30 (bluer).
4. Press Play and walk in. Volumes of a higher `priority` lie over lower
   ones; `weight` 0..1 fades a whole volume.

## 4. Fog, clouds and bounced light

- **Fog in a hollow**: "Create > Volume > Fog volume", a flat wide box at
  the bottom of the hollow, `density` 0.05. `noiseStrength` makes it
  billow, `wind` carries the billows. A torch or a car's headlights shine
  through it as a cone; a light's `volumetric` 0 keeps it out of the fog.
- **Clouds**: on the sky material of the `Physical` shader tick `clouds`;
  `cloudCoverage` goes from clear (0) through cloudy (0.6) to overcast (1).
  Clouds shade the ground and move with `windSpeed`.
- **Light in a room**: "Create > Volume > GI volume" over the room, `size`
  as the room. Sunlight through a window lights its depth, a red wall
  tints the floor beside it.

## 5. A cartoon or a pixel look

- **Toon materials**: make a material of the built-in `Toon` shader.
  `bands` is how many levels of brightness a light gives (3 is light, half
  tone and shadow), `rimIntensity` lights the edge of the silhouette.
- **Outline** on the camera: lines along the edges of objects and their
  sharp bends; `width` in pixels, `normalThreshold` - from what bend in
  degrees an edge gets a line.
- **Posterize**: colours in a few flat bands; **Pixelate**: big square
  pixels, `size` in pixels of the frame.

`Toon` materials, `Outline` and `colorGrading` together give a drawn look;
the realistic look is just the defaults.

## 6. A red flash on a hit, from code

A volume on the player with `shape` `Global` and `colorGrading`
(`tint`, `saturation`) or `vignette` with a red `color` fades in by its
`weight`:

```cpp
#include <yqlora/gameplay/Health.hpp>
#include <yqlora/render/PostProcessVolume.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scripting/Script.hpp>

#include <algorithm>

// On the player, beside its Health and a global PostProcessVolume.
class HitFlash : public yqlora::Script {
public:
    YQLORA_SCRIPT(HitFlash)

    void onStart() override
    {
        m_volume = node().getComponent<yqlora::PostProcessVolume>();
        auto* health = node().getComponent<yqlora::Health>();
        if (!m_volume || !health) {
            return;
        }
        m_volume->weight = 0.0f;
        health->onDamaged.connect(*this, [this](float /*amount*/, yqlora::NodeRef /*source*/) {
            m_volume->weight = 1.0f;
        });
    }

    void onUpdate(float deltaSeconds) override
    {
        if (m_volume) {
            m_volume->weight = std::max(0.0f, m_volume->weight - deltaSeconds * kFadePerSecond);
        }
    }

private:
    static constexpr float kFadePerSecond = 2.0f;

    yqlora::PostProcessVolume* m_volume = nullptr;
};
```

A camera's settings change the same way:
`camera->postProcess().set(&PostProcessEffects::vignette, &Vignette::intensity, 0.5f)`
sets the field and ticks it.

## 7. Your own effect

In Files: "Create > Post Effect" makes a shader from the template with
`#include <yqlora/post.glsl>`: `postInput(uv)` is the colour of the frame,
`postDepthAt(uv)` the depth, `postOutput(color)` writes the result. Make a
material of it and add it to `custom` of a camera or a volume: there its
point (before or after tone mapping), order and `intensity` are set, and
the intensity blends in volumes by their weight.
