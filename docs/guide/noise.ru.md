# Шум в скриптах, материалах и шейдерах

[English version](noise.md)

Один шум на всё: одни настройки дают одни значения в скрипте, в текстуре
материала и в шейдере. Здесь: холмы кистью шума, материал камня с
текстурой шума, скрипт, который качает фонарь по шуму, и шейдер со своим
шумом. Как шум устроен внутри - в [архитектуре шумов](../architecture/noise.ru.md).

## 1. Ресурс шума

1. В Файлах: "Создать ресурс > Шум", имя `Hills`. Инспектор показывает
   его настройки и превью.
2. `kind` - `Perlin`, `frequency` 0.02 (холм раз в 50 м), `fractal` -
   `FBm` с 5 `octaves`: мелкие бугры на больших холмах.
3. `warp` - `OpenSimplex2` с `warpAmplitude` 20: холмы изгибаются и
   текут, а не стоят рядами.

Каждая правка сразу идёт в файл, и всё, что сделано из этого шума, следует
за ней.

## 2. Холмы кистью шума

1. Выберите ландшафт, откройте панель "Ландшафт" и инструмент **Шум**.
2. Поставьте `Hills` в поле `noise`, радиус 30, и ведите кистью. Кисть
   поднимает землю, где шум выше нуля, и опускает, где ниже.
3. Шум берётся в осях мира: соседние штрихи и штрихи на соседнем
   ландшафте сходятся без швов.

## 3. Материал с текстурой шума

1. "Создать ресурс > Текстура шума", имя `StoneBumps`.
2. Оставьте `noise` пустым и задайте свои `settings`: `Cellular`,
   `frequency` 0.05, `cellularReturn` - `Distance2Sub`: камни с трещинами
   между ними.
3. `mapType` - `NormalMap`, `bumpStrength` 6, `seamless` включён:
   текстура повторяется без шва.
4. Создайте материал и поставьте `StoneBumps` в слот `normalMap`, как
   любую картинку.

Текстура шума - текстура: в собранной игре лежит готовая картинка, и игра
не строит её заново.

## 4. Фонарь, который качается, в скрипте

Скрипт берёт общий шум из поля и читает его по времени: фонарь качается
плавно и никогда не повторяется.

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
    // Два далёких ряда одного шума: два независимых качания.
    const float x = m_noise->sample(m_time, 0.0f) * degrees;
    const float z = m_noise->sample(m_time, 1000.0f) * degrees;
    transform().setRotation(yqlora::Quat(glm::radians(yqlora::Vec3(x, 0.0f, z))));
}
```

- `loadNoise` даёт шум ресурса; если файл меняется во время игры, возьмите
  его заново.
- Скрипт может держать и своё поле `yqlora::NoiseSettings`: инспектор
  показывает его, как настройки ресурса шума, а `yqlora::Noise(settings)`
  делает шум.
- `sample` берёт точки 2D и 3D и даёт значения от -1 до 1; `warp` даёт
  только изогнутую точку.

## 5. Шум в шейдере

`<yqlora/noise.glsl>` - тот же шум для шейдеров, с именами FastNoiseLite:

```glsl
#include <yqlora/noise.glsl>

// В стадии фрагмента шейдера поверхности: мох во впадинах скалы.
fnl_state moss = fnlCreateState(7);
moss.noise_type = FNL_NOISE_PERLIN;
moss.fractal_type = FNL_FRACTAL_FBM;
moss.frequency = 0.3;
float amount = fnlGetNoise3D(moss, vWorldPosition.x, vWorldPosition.y, vWorldPosition.z) * 0.5 + 0.5;
surface.baseColor = mix(surface.baseColor, vec3(0.2, 0.35, 0.1), smoothstep(0.55, 0.7, amount));
```

Те же настройки в `Noise` дают те же значения, поэтому скрипт может узнать,
где шейдер рисует мох.

## 6. Дым, который клубится

Модуль частиц **Шум** толкает частицы по шуму: см. дым в
[огне и дыме](fire-and-smoke.ru.md). Один `.ynoise` в поле `noise` многих
эффектов меняет их все сразу.
