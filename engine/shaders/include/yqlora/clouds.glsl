// Объёмные облака для шейдера неба. Шейдер неба, подключивший этот файл,
// пишет ещё одну функцию,
//     CloudLayer skyCloudLayer()
// - настройки своего слоя облаков (покрытие 0 - облаков нет). Движок
// собирает шейдер ещё раз с YQLORA_SKY_CLOUDS: им CloudsPass рисует облака
// вида в половине разрешения (с прошлыми кадрами) и карту тени облаков на
// земле (режим блока CloudPass). Сам sky() кладёт облака поверх неба через
// cloudsOver(), а в захвате неба (YQLORA_SKY_CAPTURE) - через
// capturedCloudsOver(), прямо по лучу.
//
// Слой облаков - оболочка вокруг планеты между двумя высотами; плотность -
// шум формы (Perlin-Worley) и шум деталей (Worley), размытые по краям
// (Schneider, "The Real-Time Volumetric Cloudscapes of Horizon Zero Dawn",
// 2015). Свет: солнце сквозь атмосферу и толщу облака с многократным
// рассеянием октавами (Hillaire, 2016) и свет неба сверху и снизу.
#ifndef YQLORA_CLOUDS_GLSL
#define YQLORA_CLOUDS_GLSL

#include <yqlora/atmosphere.glsl>
#include <yqlora/uniforms.glsl>

// Шум облаков (CloudsPass): форма - r Perlin-Worley, gba Worley трёх частот;
// детали - rgb Worley трёх частот. Повторяются по всем осям.
layout(set = 0, binding = 6) uniform sampler3D cloudShapeNoise;
layout(set = 0, binding = 7) uniform sampler3D cloudDetailNoise;
// Облака вида после прохода облаков: rgb - свет, a - пропускание.
layout(set = 1, binding = 15) uniform sampler2D viewClouds;

// Что рисует вариант облаков (CloudsPass): облака вида или карту тени.
const int YQLORA_CLOUD_PASS_VIEW = 0;
const int YQLORA_CLOUD_PASS_SHADOW = 1;

// Повторяет CloudPassUniforms в CloudsPass.cpp.
layout(set = 3, binding = 5, std140) uniform CloudPass {
    int mode;
} cloudPass;

// Настройки слоя облаков.
struct CloudLayer {
    // 0 - облаков нет, 1 - сплошные.
    float coverage;
    // Множитель плотности.
    float density;
    // 0 - плоские слои, 1 - высокие кучевые.
    float type;
    // Высоты низа и верха слоя над землёй, метры.
    float bottom;
    float top;
    // Насколько шум деталей размывает края.
    float erosion;
    // Множитель размера облаков.
    float scale;
    // Сдвиг ветром к этому кадру, метры (мир).
    vec3 windOffset;
    // Множители света облаков (линейный цвет и яркость), для стиля.
    vec3 tint;
    float brightness;
};

// Сторона ячейки шума формы на земле, км: облака - в несколько раз мельче.
const float YQLORA_CLOUD_SHAPE_TILE = 8.0;
const float YQLORA_CLOUD_DETAIL_TILE = 0.8;
// Пятна покрытия: шум формы в этом масштабе, км.
const float YQLORA_CLOUD_WEATHER_TILE = 40.0;
// Ослабление в облаке плотности 1, на км.
const float YQLORA_CLOUD_EXTINCTION = 40.0;
// Шаги вдоль луча и их длина, км.
const int YQLORA_CLOUD_MIN_STEPS = 24;
const int YQLORA_CLOUD_MAX_STEPS = 96;
const float YQLORA_CLOUD_STEP = 0.2;
// Не дальше этого по лучу, км: у горизонта слой тянется бесконечно.
const float YQLORA_CLOUD_MAX_DISTANCE = 60.0;
// Шаги к солнцу и длина первого, км (каждый следующий вдвое длиннее).
const int YQLORA_CLOUD_LIGHT_STEPS = 6;
const float YQLORA_CLOUD_LIGHT_STEP = 0.05;
// Ниже этого пропускания облако дальше не видно.
const float YQLORA_CLOUD_OPAQUE = 0.01;
// Октавы многократного рассеяния: доля энергии, ослабления и
// направленности каждой следующей.
const int YQLORA_CLOUD_OCTAVES = 4;
const float YQLORA_CLOUD_OCTAVE_SHARE = 0.5;
// Ослабление каждой следующей октавы: свет, рассеянный много раз, проходит
// толщу облака много легче.
const float YQLORA_CLOUD_OCTAVE_ATTENUATION = 0.25;
// Свет неба внутри облака рассеивается много раз и доходит глубже, чем
// одно его прямое попадание: во столько раз больше.
const float YQLORA_CLOUD_SKY_SCATTERING = 2.0;
// Рассеяние вперёд (серебряный край к солнцу) и назад, их смесь.
const float YQLORA_CLOUD_FORWARD = 0.8;
const float YQLORA_CLOUD_BACKWARD = -0.3;
const float YQLORA_CLOUD_FORWARD_SHARE = 0.7;
// Рассеянный свет солнца глубоко в облаке (двухпотоковое приближение):
// пропускание толщи tau - 1 / (1 + k tau), k = 3/4 (1 - g) при средней
// направленности рассеяния g облачной капли.
const float YQLORA_CLOUD_DIFFUSION = 0.75 * (1.0 - 0.85);
// Затемнение плотных мест (эффект "пороха"), доля.
const float YQLORA_CLOUD_POWDER = 0.5;
// Доля света неба снизу облака (от земли) против света сверху.
const float YQLORA_CLOUD_GROUND_LIGHT = 0.3;
// Степень покрытия, с которой оно заливает слой целиком: у 1 - сплошные.
const float YQLORA_CLOUD_OVERCAST_POWER = 8.0;
// Веса трёх частот Worley в одном значении шума: крупная весит больше.
const vec3 YQLORA_CLOUD_OCTAVE_WEIGHTS = vec3(0.625, 0.25, 0.125);
// Покрытие в пятнах погоды: от этой доли заданного до 1 + её же.
const float YQLORA_CLOUD_WEATHER_LOW = 0.6;
// Насколько глубоко детали размывают край облака, доля плотности.
const float YQLORA_CLOUD_EROSION_DEPTH = 0.4;
// Доля высоты слоя у низа, где края - клочьями, а не клубами.
const float YQLORA_CLOUD_WISPY_BOTTOM = 0.1;
// Шум шагов меняется каждый кадр вида по кругу кадров.
const int YQLORA_CLOUD_NOISE_FRAMES = 64;
const float YQLORA_CLOUD_NOISE_SHIFT = 5.588238;

float cloudRemap(float value, float low, float high, float newLow, float newHigh)
{
    return newLow + (value - low) / max(high - low, 1e-4) * (newHigh - newLow);
}

// Профиль плотности по высоте слоя (0 - низ, 1 - верх) для типа type.
float cloudHeightProfile(float height, float type)
{
    float layer = smoothstep(0.0, 0.1, height) * (1.0 - smoothstep(0.2, 0.35, height));
    float heap = smoothstep(0.0, 0.15, height) * (1.0 - smoothstep(0.5, 0.95, height));

    return mix(layer, heap, type);
}

// Радиусы низа и верха слоя от центра планеты, км.
vec2 cloudShell(CloudLayer layer)
{
    return atmosphere.bottomRadius + vec2(layer.bottom, max(layer.top, layer.bottom + 0.01)) / YQLORA_METRES_PER_KM;
}

// Плотность облака (ослабление на км) в точке planet (км, центр планеты в нуле).
float cloudDensity(CloudLayer layer, vec3 planet, bool detailed)
{
    vec2 shell = cloudShell(layer);
    float height = (length(planet) - shell.x) / (shell.y - shell.x);
    if (height <= 0.0 || height >= 1.0) {
        return 0.0;
    }
    vec3 point = planet + layer.windOffset / YQLORA_METRES_PER_KM;
    float scale = max(layer.scale, 0.01);
    float weather = texture(cloudShapeNoise, point / (YQLORA_CLOUD_WEATHER_TILE * scale)).r;
    float coverage = clamp(
        layer.coverage * (YQLORA_CLOUD_WEATHER_LOW + 2.0 * (1.0 - YQLORA_CLOUD_WEATHER_LOW) * weather),
        0.0,
        1.0
    );
    coverage = mix(coverage, 1.0, pow(clamp(layer.coverage, 0.0, 1.0), YQLORA_CLOUD_OVERCAST_POWER));
    if (coverage <= 0.0) {
        return 0.0;
    }
    vec4 shape = texture(cloudShapeNoise, point / (YQLORA_CLOUD_SHAPE_TILE * scale));
    float lowFrequencies = dot(shape.gba, YQLORA_CLOUD_OCTAVE_WEIGHTS);
    float base = clamp(cloudRemap(shape.r, lowFrequencies - 1.0, 1.0, 0.0, 1.0), 0.0, 1.0);
    base = mix(base, 1.0, pow(coverage, YQLORA_CLOUD_OVERCAST_POWER)) * cloudHeightProfile(height, layer.type);
    float cloud = clamp(cloudRemap(base, 1.0 - coverage, 1.0, 0.0, 1.0), 0.0, 1.0) * coverage;
    if (cloud <= 0.0) {
        return 0.0;
    }
    if (detailed) {
        vec3 detail = texture(cloudDetailNoise, point / (YQLORA_CLOUD_DETAIL_TILE * scale)).rgb;
        float fine = dot(detail, YQLORA_CLOUD_OCTAVE_WEIGHTS);
        // Низ облака - клочьями, верх - клубами.
        float edges = mix(fine, 1.0 - fine, clamp(height / YQLORA_CLOUD_WISPY_BOTTOM, 0.0, 1.0));
        cloud = clamp(cloudRemap(cloud, edges * layer.erosion * YQLORA_CLOUD_EROSION_DEPTH, 1.0, 0.0, 1.0), 0.0, 1.0);
    }

    return cloud * layer.density * YQLORA_CLOUD_EXTINCTION;
}

float cloudPhase(float cosAngle, float g)
{
    float denominator = 1.0 + g * g - 2.0 * g * cosAngle;

    return (1.0 - g * g) / (4.0 * YQLORA_ATMOSPHERE_PI * denominator * sqrt(denominator));
}

// Отрезок луча (км) внутри слоя; x > y - луч слой не проходит. Луч в землю
// кончается у земли.
vec2 cloudSegment(CloudLayer layer, vec3 origin, vec3 direction)
{
    vec2 shell = cloudShell(layer);
    float radius = length(origin);
    float b = dot(origin, direction);
    // c = r^2 - R^2 произведением: без потери точности у больших радиусов.
    float bottomC = (radius - shell.x) * (radius + shell.x);
    float topC = (radius - shell.y) * (radius + shell.y);
    float ground = raySphere(origin, direction, atmosphere.bottomRadius);
    float bottomDiscriminant = b * b - bottomC;
    float topDiscriminant = b * b - topC;
    if (topDiscriminant < 0.0) {
        return vec2(1.0, 0.0);
    }
    float topNear = -b - sqrt(topDiscriminant);
    float topFar = -b + sqrt(topDiscriminant);
    vec2 segment;
    if (radius < shell.x) {
        // Под слоем: от низа до верха, если луч не ушёл в землю.
        if (ground > 0.0) {
            return vec2(1.0, 0.0);
        }
        segment = vec2(-b + sqrt(max(bottomDiscriminant, 0.0)), topFar);
    } else if (radius < shell.y) {
        // В слое: до низа, если луч его встречает, иначе до верха.
        float bottomNear = bottomDiscriminant >= 0.0 ? -b - sqrt(bottomDiscriminant) : -1.0;
        segment = vec2(0.0, bottomNear > 0.0 ? bottomNear : topFar);
    } else {
        // Над слоем.
        if (topNear < 0.0) {
            return vec2(1.0, 0.0);
        }
        float bottomNear = bottomDiscriminant >= 0.0 ? -b - sqrt(bottomDiscriminant) : -1.0;
        segment = vec2(topNear, bottomNear > 0.0 ? bottomNear : topFar);
    }
    segment.y = min(segment.y, segment.x + YQLORA_CLOUD_MAX_DISTANCE);

    return segment;
}

// Облака вдоль луча direction из камеры вида: rgb - их свет (ниты) с
// воздухом перед ними, a - пропускание. noise (0..1) сдвигает шаги внутри
// своих отрезков: шум, который убирают прошлые кадры.
vec4 marchClouds(CloudLayer layer, vec3 direction, float noise)
{
    if (layer.coverage <= 0.0 || layer.density <= 0.0) {
        return vec4(0.0, 0.0, 0.0, 1.0);
    }
    vec3 origin = atmospherePosition(view.cameraPosition);
    vec2 segment = cloudSegment(layer, origin, direction);
    if (segment.x >= segment.y || segment.x > YQLORA_CLOUD_MAX_DISTANCE) {
        return vec4(0.0, 0.0, 0.0, 1.0);
    }
    int steps = clamp(int((segment.y - segment.x) / YQLORA_CLOUD_STEP), YQLORA_CLOUD_MIN_STEPS, YQLORA_CLOUD_MAX_STEPS);
    float stepLength = (segment.y - segment.x) / float(steps);
    vec3 toSun = atmosphereToSun();
    float cosAngle = dot(direction, toSun);
    vec2 shell = cloudShell(layer);
    vec3 skyAbove = atmosphereSky(vec3(0.0, 1.0, 0.0)) * YQLORA_CLOUD_SKY_SCATTERING;
    vec3 skyBelow = skyAbove * YQLORA_CLOUD_GROUND_LIGHT * atmosphere.groundAlbedo;

    vec3 light = vec3(0.0);
    float transmittance = 1.0;
    float weightedDistance = 0.0;
    for (int i = 0; i < steps && transmittance > YQLORA_CLOUD_OPAQUE; ++i) {
        float distanceKm = segment.x + (float(i) + noise) * stepLength;
        vec3 point = origin + direction * distanceKm;
        float extinction = cloudDensity(layer, point, true);
        if (extinction <= 0.0) {
            continue;
        }
        // Толща облака к солнцу: шаги всё длиннее.
        float toSunDepth = 0.0;
        float lightStep = YQLORA_CLOUD_LIGHT_STEP;
        vec3 lightPoint = point;
        for (int j = 0; j < YQLORA_CLOUD_LIGHT_STEPS; ++j) {
            lightPoint += toSun * lightStep;
            toSunDepth += cloudDensity(layer, lightPoint, false) * lightStep;
            lightStep *= 2.0;
        }
        vec3 sunLight = frame.hasSun != 0 ? frame.sunColor * transmittanceToSun(point, toSun) : vec3(0.0);
        vec3 sun = vec3(0.0);
        float share = 1.0;
        float attenuation = 1.0;
        float directionality = 1.0;
        for (int octave = 0; octave < YQLORA_CLOUD_OCTAVES; ++octave) {
            float phase = mix(
                cloudPhase(cosAngle, YQLORA_CLOUD_BACKWARD * directionality),
                cloudPhase(cosAngle, YQLORA_CLOUD_FORWARD * directionality),
                YQLORA_CLOUD_FORWARD_SHARE
            );
            sun += share * phase * exp(-toSunDepth * attenuation) * sunLight;
            share *= YQLORA_CLOUD_OCTAVE_SHARE;
            attenuation *= YQLORA_CLOUD_OCTAVE_ATTENUATION;
            directionality *= YQLORA_CLOUD_OCTAVE_SHARE;
        }
        sun *= mix(1.0, 1.0 - exp(-2.0 * extinction * stepLength), YQLORA_CLOUD_POWDER);
        // Свет, который дошёл сюда многими рассеяниями во все стороны:
        // то, что не дали октавы прямого света.
        float diffused = max(1.0 / (1.0 + YQLORA_CLOUD_DIFFUSION * toSunDepth) - exp(-toSunDepth), 0.0);
        sun += sunLight * diffused / (4.0 * YQLORA_ATMOSPHERE_PI);
        float height = clamp((length(point) - shell.x) / (shell.y - shell.x), 0.0, 1.0);
        vec3 sky = mix(skyBelow, skyAbove, height);
        vec3 source = (sun + sky) * layer.tint * layer.brightness;
        // Свет и ослабление в шаге вместе (Hillaire, Frostbite 2015).
        float passed = exp(-extinction * stepLength);
        light += transmittance * source * (1.0 - passed);
        weightedDistance += distanceKm * transmittance * (1.0 - passed);
        transmittance *= passed;
    }
    // Дальше порога облако непрозрачно: остаток пропускания не пустил бы
    // сквозь него и диск солнца, который ярче неба в миллионы раз.
    if (transmittance <= YQLORA_CLOUD_OPAQUE) {
        transmittance = 0.0;
    }
    float covered = 1.0 - transmittance;
    if (covered <= 0.0) {
        return vec4(0.0, 0.0, 0.0, 1.0);
    }
    // Воздух между камерой и облаком: его пропускание и свет, как у
    // поверхности на этом расстоянии. Таблица воздушной перспективы - по
    // экрану вида, у грани куба захвата её нет.
#ifndef YQLORA_SKY_CAPTURE
    if (atmosphere.enabled != 0 && atmosphere.aerialPerspective > 0.0) {
        float distanceKm = min(weightedDistance / covered, YQLORA_AERIAL_DISTANCE);
        vec4 clip = view.viewProjection * vec4(direction, 0.0);
        vec2 uv = clamp(clip.xy / clip.w * 0.5 + 0.5, 0.0, 1.0);
        float count = aerialSliceCount();
        float slice = clamp(sqrt(distanceKm / YQLORA_AERIAL_DISTANCE) * count - 0.5, 0.0, count - 1.0);
        vec4 air = aerialSlice(floor(slice), uv);
        light = light * air.a + air.rgb * frame.sunColor * covered;
    }
#endif

    return vec4(light, transmittance);
}

// Шагов к солнцу через слой у карты тени: плотность та же, что на небе
// (с деталями), иначе тень шире видимых облаков.
const int YQLORA_CLOUD_SHADOW_STEPS = 16;

// Доля света солнца, которая проходит слой облаков до точки ground (мир,
// метры) на земле. Без солнца - 1.
float cloudShadowAt(CloudLayer layer, vec3 ground)
{
    if (frame.hasSun == 0 || layer.coverage <= 0.0 || layer.density <= 0.0) {
        return 1.0;
    }
    vec3 origin = atmospherePosition(ground);
    vec3 toSun = atmosphereToSun();
    vec2 segment = cloudSegment(layer, origin, toSun);
    if (segment.x >= segment.y) {
        return 1.0;
    }
    float stepLength = (segment.y - segment.x) / float(YQLORA_CLOUD_SHADOW_STEPS);
    float depth = 0.0;
    for (int i = 0; i < YQLORA_CLOUD_SHADOW_STEPS; ++i) {
        depth += cloudDensity(layer, origin + toSun * (segment.x + (float(i) + 0.5) * stepLength), true) * stepLength;
    }

    return exp(-depth);
}

// Облака прямо по лучу direction поверх неба color: для захвата неба в
// освещение, где своего прохода облаков нет.
vec3 capturedCloudsOver(CloudLayer layer, vec3 color, vec3 direction)
{
    vec4 clouds = marchClouds(layer, direction, 0.5);

    return color * clouds.a + clouds.rgb;
}

// Облака вида (CloudsPass) поверх неба color в направлении direction.
vec3 cloudsOver(vec3 color, vec3 direction)
{
    vec4 clip = view.unjitteredViewProjection * vec4(direction, 0.0);
    vec4 clouds = texture(viewClouds, clip.xy / clip.w * 0.5 + 0.5);

    return color * clouds.a + clouds.rgb;
}

#if defined(YQLORA_SKY_CLOUDS) && defined(YQLORA_FRAGMENT)
// Шум шагов в пикселе (Jimenez), свой в каждом кадре вида: прошлые кадры
// прохода облаков его усредняют.
float cloudStepNoise()
{
    float frameIndex = float(view.frame % YQLORA_CLOUD_NOISE_FRAMES);
    vec2 pixel = gl_FragCoord.xy + YQLORA_CLOUD_NOISE_SHIFT * frameIndex;

    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
}
#endif

#endif
