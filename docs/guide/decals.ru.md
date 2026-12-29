# Следы пуль и грязь

[English version](decals.md)

Декаль - картинка, спроецированная на поверхности: след пули, пятно
грязи, подпалина, лужа, разметка, плакат на стене. Она ложится в
поверхность до освещения, поэтому свет, тени и отражённый свет видят её
частью стены. Как это устроено внутри - в
[архитектуре декалей](../architecture/decals.ru.md).

## 1. Пятно на стене

1. Наведите окно сцены на стену. Правый щелчок в дереве сцены: "Создать >
   Декаль". Узел встаёт в точку стены под взглядом и смотрит в неё; на нём
   сразу тёмное пятно - встроенный материал `Default Decal`.
2. У выбранной декали видна её коробка и стрелка: декаль проецирует вдоль
   стрелки (ось -Z узла) на всё, что внутри коробки. `size` - размер
   картинки (x, y) и глубина, на которую она проникает (z); двигайте,
   поворачивайте и растягивайте узел как любой другой.
3. `opacity` - непрозрачность. `angleFade` гасит декаль на поверхностях,
   повёрнутых от проекции, чтобы пятно не тянулось по боку стены
   полосой; 0 - декаль ложится на всё в коробке.
4. `layers` - на какие слои объектов она ложится: снимите слой
   персонажей, и кровь на полу не окажется на ногах игрока. `priority` -
   кто сверху, когда декали перекрываются.

## 2. Своя картинка

1. В Файлах: "Создать > Материал декали". Материал начинается копией
   `Default Decal` на встроенном шейдере `Decal`.
2. Поставьте в него карты: `baseColorMap` - цвет, альфа - где декаль есть
   (покрытие); `normalMap` - вмятины и царапины; `ormMap` - шероховатость
   (G) и металличность (B); `emissionMap` с `emissionIntensity` -
   свечение (светящаяся надпись).
3. Поля `affects*` говорят, что декаль меняет под собой: `affectsColor`,
   `affectsNormal`, `affectsRoughness`, `affectsMetallic` (0..1). Перетащите
   материал в поле `material` декали.

## 3. Лужа: только блеск

Лужа не меняет цвет пола, только делает его гладким: материал декали с
`affectsColor` 0, `affectsNormal` 0, `affectsRoughness` 1 и `roughness`
0.05; форму лужи задаёт альфа `baseColorMap`. Пол под ней начинает
отражать небо и лампы, а его цвет и рисунок остаются.

## 4. Следы пуль из кода

Следов пуль много, и они недолгие: для них - пул без узлов,
`decals().spawn`. Скрипт на камере игрока:

```cpp
#pragma once

#include <yqlora/input/Input.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/render/DecalSystem.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/Script.hpp>

class Gun : public yqlora::Script {
public:
    YQLORA_SCRIPT(Gun)

    yqlora::Ref<yqlora::MaterialAsset> hole;  // сюда - материал декали следа

    YQLORA_FIELDS(field("hole", &Gun::hole))

    void onUpdate(float /*deltaSeconds*/) override
    {
        if (!input().wasActionPressed("Fire")) {
            return;
        }
        const yqlora::Node3D& camera = node3D();
        const auto hit = physics().raycast(camera.worldPosition(), camera.worldForward(), kRange);
        if (!hit) {
            return;
        }
        // След едет вместе с тем, во что попали (ящик), и пропадает с ним.
        auto* target = dynamic_cast<yqlora::Node3D*>(scene().find(hit->node));
        decals().spawn(
            hole,
            hit->point,
            hit->normal,
            yqlora::Vec3(kHoleSize, kHoleSize, kHoleDepth),
            kHoleSeconds,
            {.angleDegrees = m_turn, .attachTo = target}
        );
        // Каждый след повёрнут иначе: одинаковые отверстия видно сразу.
        m_turn += kTurnStep;
    }

private:
    static constexpr float kRange = 100.0f;
    static constexpr float kHoleSize = 0.08f;
    static constexpr float kHoleDepth = 0.1f;
    static constexpr float kHoleSeconds = 30.0f;
    static constexpr float kTurnStep = 137.0f;

    float m_turn = 0.0f;
};
```

След живёт заданные секунды и гаснет в конце жизни; 0 секунд - пока его
не вытеснят. Сразу живут не больше `maxDecals` следов из "Настройки
проекта > Графика" (по умолчанию 256): сверх этого самые старые гаснут
первыми. `spawn` возвращает ручку: `decals().remove(handle)`,
`decals().alive(handle)`; `decals().clear()` убирает все следы (новый
раунд). У декали-узла есть `fadeOut(seconds)`: она гаснет со временем игры
и выключается (лужа высохла).

## 5. Капли оставляют следы

Частицы оставляют декали сами: в модуле `Collision` эффекта поставьте
материал в `decal`. Каждый удар частицы ставит след из пула в точку
удара по нормали поверхности: `decalSize` - его сторона, `decalLifetime` -
сколько он живёт, `decalChance` - доля ударов, которые оставляют след, а
`decalsPerSecond` не даёт ливню засыпать всё следами. Так брызги крови
остаются на стене, а искры от сварки - на полу.

## 6. Свой шейдер декали

В Файлах: "Создать > Шейдер декали" делает шейдер из шаблона с
`#include <yqlora/decal.glsl>`. Он пишет одну функцию - поверхность
декали в точке картинки:

```glsl
DecalSurface decalSurface(vec2 uv)
{
    DecalSurface surface = defaultDecalSurface();
    float fromCenter = length(uv - vec2(0.5)) * 2.0;
    surface.baseColor = material.color.rgb;
    surface.mask = 1.0 - smoothstep(0.7, 1.0, fromCenter);
    return surface;
}
```

Функция не считается каждый кадр: движок запекает её, когда материал или
его текстуры меняются, поэтому декаль кодом не дороже декали картинкой.
Поля `affects*` и `emissionIntensity` движок читает из материала сам.

## 7. Сколько декалей

В кадре помещается до 8192 декалей (сверх этого остаются самые важные
по `priority`, потом ближние к камере), а предела на предмет нет: пол
под сотнями следов показывает каждый. Пиксель проверяет только декали
рядом с собой, поэтому много декалей, разбросанных по уровню, стоят
примерно как несколько. Неподвижные декали ничего не стоят процессору
между кадрами: движок раскладывает их один раз и снова - только когда
декаль сдвинулась, выросла или появилась.

Декали пула (`spawn`, удары частиц) заменяют прежние декали того же
материала ближе половины своей стороны, поэтому очередь в одну точку
оставляет один свежий след, а не кучу. Чтобы следы копились (например,
кровь), передайте в options `replaceShare = 0` (или поставьте 0 в
`decalReplaceShare` модуля `Collision`).
