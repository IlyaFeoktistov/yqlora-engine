# Noise in scripts, materials and shaders

[Русская версия](noise.ru.md)

One noise for everything: the same settings give the same values in a
script, in a texture of a material and in a shader. Here: hills painted
with a noise brush, a stone material with a noise texture, a script that
sways a lamp by a noise and a shader that makes its own noise. How noise
works inside is in the [noise architecture](../architecture/noise.md).

## 1. A noise resource

1. In Files: "Create resource > Noise", name it `Hills`. The inspector
   shows its settings and a preview.
2. `kind` - `Perlin`, `frequency` 0.02 (one hill every 50 m),
   `fractal` - `FBm` with 5 `octaves`: small bumps on the large hills.
3. `warp` - `OpenSimplex2` with `warpAmplitude` 20: the hills bend and
   flow instead of standing in rows.

Every change goes to the file at once, and everything made from this
noise follows it.

## 2. Hills with the noise brush

1. Select the terrain, open the Terrain panel and choose the tool
   **Noise**.
2. Put `Hills` into the `noise` field, set the radius to 30 and paint.
   The brush raises the ground where the noise is above zero and lowers it
   where it is below.
3. The noise is taken in world axes: strokes next to each other, and
   strokes on a neighbouring terrain, join without seams.

## 3. A material with a noise texture

1. "Create resource > Noise Texture", name it `StoneBumps`.
2. Leave `noise` empty and set its own `settings`: `Cellular`,
   `frequency` 0.05, `cellularReturn` - `Distance2Sub`: stones with cracks
   between them.
3. `mapType` - `NormalMap`, `bumpStrength` 6, `seamless` on: the texture
   tiles without a seam.
4. Create a material and put `StoneBumps` into its `normalMap` slot like
   any picture.

A noise texture is a texture: the built game holds the finished image and
does not make it again.

## 4. A lamp that sways in a script

A script takes a shared noise from a field and samples it by time: the
lamp sways smoothly and never repeats.

```cpp
#pragma once

#include <yqlora/math/NoiseResource.hpp>
#include <yqlora/scripting/Script.hpp>

#include <optional>

class SwayingLamp : public yqlora::Script {
public:
    YQLORA_SCRIPT(SwayingLamp)

    yqlora::Ref<yqlora::NoiseAsset> noise;
    float degrees = 10.0f;

    YQLORA_FIELDS(field("noise", &SwayingLamp::noise), field("degrees", &SwayingLamp::degrees).range(0.0f, 45.0f))

protected:
    void onStart() override;
    void onUpdate(float deltaSeconds) override;

private:
    std::optional<yqlora::Noise> m_noise;
    float m_time = 0.0f;
};
```

```cpp
#include "SwayingLamp.hpp"

#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>

#include <glm/gtc/quaternion.hpp>

YQLORA_REGISTER_SCRIPT(SwayingLamp).requiresNode<yqlora::Node3D>();

void SwayingLamp::onStart()
{
    m_noise = yqlora::loadNoise(scene(), noise);
}

void SwayingLamp::onUpdate(float deltaSeconds)
{
    if (!m_noise) {
        return;
    }
    m_time += deltaSeconds;
    // Two far apart rows of the same noise: two independent swings.
    const float x = m_noise->sample(m_time, 0.0f) * degrees;
    const float z = m_noise->sample(m_time, 1000.0f) * degrees;
    transform().setRotation(yqlora::Quat(glm::radians(yqlora::Vec3(x, 0.0f, z))));
}
```

- `loadNoise` gives the noise of the resource; take it again if the file
  changes during the game.
- A script can also keep its own `yqlora::NoiseSettings` field: the
  inspector shows it like the settings of a noise resource, and
  `yqlora::Noise(settings)` makes the noise.
- `sample` takes 2D or 3D points and gives values from -1 to 1; `warp`
  gives only the bent point.

## 5. A noise in a shader

`<yqlora/noise.glsl>` is the same noise for shaders, with the names of
FastNoiseLite:

```glsl
#include <yqlora/noise.glsl>

// In the fragment stage of a surface shader: moss in the hollows of a rock.
fnl_state moss = fnlCreateState(7);
moss.noise_type = FNL_NOISE_PERLIN;
moss.fractal_type = FNL_FRACTAL_FBM;
moss.frequency = 0.3;
float amount = fnlGetNoise3D(moss, vWorldPosition.x, vWorldPosition.y, vWorldPosition.z) * 0.5 + 0.5;
surface.baseColor = mix(surface.baseColor, vec3(0.2, 0.35, 0.1), smoothstep(0.55, 0.7, amount));
```

The same settings in a `Noise` give the same values, so a script can find
where the shader draws moss.

## 6. Smoke that billows

The particle module **Noise** pushes particles by a noise: see the smoke
in [fire and smoke](fire-and-smoke.md). One `.ynoise` in the `noise` field
of many effects changes them all at once.
