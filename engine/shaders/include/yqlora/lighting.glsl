// Освещение PBR metallic-roughness, как в glTF (brdf.glsl): источники кадра,
// свет и отражения неба, свечение, дымка. Всё в линейном RGB и в физических
// единицах: свет в люксах и канделах, результат - яркость в нитах.
#ifndef YQLORA_LIGHTING_GLSL
#define YQLORA_LIGHTING_GLSL

#include <yqlora/atmosphere.glsl>
#include <yqlora/brdf.glsl>
#include <yqlora/cloud_shadow.glsl>
#include <yqlora/exposure.glsl>
#include <yqlora/fog.glsl>
#include <yqlora/gi.glsl>
#include <yqlora/velocity.glsl>
#include <yqlora/harmonics.glsl>
#include <yqlora/instance.glsl>
#include <yqlora/occlusion.glsl>
#include <yqlora/screen_gi.glsl>
#include <yqlora/shadows.glsl>
#include <yqlora/uniforms.glsl>

// Защита от деления на ноль у источника.
const float YQLORA_MIN_DISTANCE_SQUARED = 0.0001;

// Свет неба (EnvironmentLighting в C++): рассеянный - 9 коэффициентов
// гармоник (пиксель i - коэффициент i), отражённый - куб с мипами по
// шероховатости и таблица BRDF (split-sum).
layout(set = 0, binding = 3) uniform sampler2D ambientHarmonics;
layout(set = 0, binding = 4) uniform samplerCube environmentSpecular;
layout(set = 0, binding = 5) uniform sampler2D environmentBrdf;

// Затенение окружением вида (occlusion.glsl), тексель на пиксель кадра.
layout(set = 1, binding = 13) uniform sampler2D viewAmbientOcclusion;

// Что поверхность в точке: шейдер заполняет, shade() освещает.
struct Surface {
    // В мире.
    vec3 position;
    // В мире, единичная.
    vec3 normal;
    // Линейный цвет.
    vec3 baseColor;
    float alpha;
    float metallic;
    float roughness;
    // Затенение света и отражений неба: 1 - не затенено. Прямой свет не гасит.
    float occlusion;
    // Свечение: яркость в нитах по каналам.
    vec3 emission;
    // Насколько свечение подчиняется экспозиции камеры: 1 - физически, 0 -
    // на экране всегда той же яркости, что задана.
    float emissionExposureWeight;
};

#include <yqlora/decals.glsl>

// Варианты без цвета: векторы движения (сдвиг пикселя вместо цвета) и
// глубина (карты теней, предпроход: света и цвета нет, поэтому всё, что шло
// только в цвет, компилятор выбрасывает; остаётся то, что фрагмент отбросил
// до освещения - альфа-тест). Любое освещение начинается с них:
//     #ifndef YQLORA_SHADES_COLOR
//         return uncoloredResult(surface.alpha);
//     #else
// Растворение уровня детализации (discardLodFade) - тоже здесь и в начале
// цветного освещения.
#if defined(YQLORA_IMPOSTOR_CAPTURE) && defined(YQLORA_FRAGMENT)
// Запекание импостера (ImpostorBaker): вместо света - поверхность, по
// набору каналов за проход (channel). Цели и их форматы - в ImpostorBaker.
layout(set = 1, binding = 19, std140) uniform ImpostorBake {
    // xyz - центр сферы импостера в осях меша, w - её радиус.
    vec4 centerRadius;
    // xyz - направление кадра на зрителя.
    vec4 direction;
    int channel;
} impostorBake;

// Каналы: повторяют ImpostorChannel в ImpostorBaker.hpp.
#define YQLORA_IMPOSTOR_COLOR 0
#define YQLORA_IMPOSTOR_NORMAL_DEPTH 1
#define YQLORA_IMPOSTOR_SURFACE 2
#define YQLORA_IMPOSTOR_EMISSION 3

// Поверхность в канал запекания; альфа 1 - пиксель покрыт.
vec4 impostorCaptureResult(Surface surface)
{
    if (impostorBake.channel == YQLORA_IMPOSTOR_COLOR) {
        return vec4(surface.baseColor, 1.0);
    }
    if (impostorBake.channel == YQLORA_IMPOSTOR_NORMAL_DEPTH) {
        // Глубина от передней точки сферы (0) до задней (1) вдоль взгляда.
        float radius = impostorBake.centerRadius.w;
        float ahead = dot(surface.position - impostorBake.centerRadius.xyz, impostorBake.direction.xyz);
        float depth = clamp((radius - ahead) / (2.0 * radius), 0.0, 1.0);

        return vec4(normalize(surface.normal) * 0.5 + 0.5, depth);
    }
    if (impostorBake.channel == YQLORA_IMPOSTOR_SURFACE) {
        return vec4(surface.occlusion, surface.roughness, surface.metallic, 1.0);
    }

    return vec4(surface.emission, 1.0);
}

// Шейдер без поверхности (только свечение) запекается чёрным, с нормалью
// вверх, на середине глубины.
vec4 uncoloredResult(float alpha)
{
    if (impostorBake.channel == YQLORA_IMPOSTOR_NORMAL_DEPTH) {
        return vec4(0.5, 1.0, 0.5, 0.5);
    }
    if (impostorBake.channel == YQLORA_IMPOSTOR_SURFACE) {
        return vec4(1.0, 1.0, 0.0, 1.0);
    }

    return vec4(0.0, 0.0, 0.0, 1.0);
}
#elif defined(YQLORA_VELOCITY) && defined(YQLORA_FRAGMENT)
vec4 uncoloredResult(float alpha)
{
    discardLodFade();
    return vec4(screenVelocity(), 0.0, alpha);
}
#elif defined(YQLORA_DEPTH)
vec4 uncoloredResult(float alpha)
{
    discardLodFade();
    return vec4(0.0, 0.0, 0.0, alpha);
}
#else
#define YQLORA_SHADES_COLOR
#endif

// Множитель свечения: с весом 0 оно делится на экспозицию, которую потом
// получит всё, и на экране остаётся его заданная яркость.
float emissionScale(float exposureWeight)
{
    return mix(1.0 / max(exposure(), YQLORA_MIN_EXPOSURE), 1.0, exposureWeight);
}

// Свечение без освещения (частицы, вывески): дымка и туман по пути до
// камеры и экспозиция вида, как у свечения в shade().
vec4 shadeUnlit(vec3 position, vec3 emission, float exposureWeight, float alpha)
{
#ifndef YQLORA_SHADES_COLOR
    return uncoloredResult(alpha);
#else
    discardLodFade();
    vec3 color = applyAerialPerspective(emission * emissionScale(exposureWeight), position);

    return vec4(exposed(applyVolumetricFog(color, position)), alpha);
#endif
}

// Белая неметаллическая поверхность средней шероховатости.
Surface defaultSurface(vec3 position, vec3 normal)
{
    Surface surface;
    surface.position = position;
    surface.normal = normal;
    surface.baseColor = vec3(1.0);
    surface.alpha = 1.0;
    surface.metallic = 0.0;
    surface.roughness = 0.5;
    surface.occlusion = 1.0;
    surface.emission = vec3(0.0);
    surface.emissionExposureWeight = 1.0;

    return surface;
}

// Яркость в нитах от одного источника: toLight - единичное направление к
// нему, illuminance - освещённость от него в люксах на площадке, повёрнутой к
// нему. Белая рассеивающая поверхность, повёрнутая к источнику, получает
// illuminance / пи.
vec3 lightContribution(Surface surface, vec3 toView, vec3 toLight, vec3 illuminance)
{
    float cosNormalLight = dot(surface.normal, toLight);
    if (cosNormalLight <= 0.0) {
        return vec3(0.0);
    }
    vec3 halfway = normalize(toView + toLight);
    float cosNormalView = max(dot(surface.normal, toView), YQLORA_MIN_COSINE);
    float cosNormalHalf = max(dot(surface.normal, halfway), 0.0);
    float cosViewHalf = max(dot(toView, halfway), 0.0);
    float roughness = max(surface.roughness, YQLORA_MIN_ROUGHNESS);
    float alpha = roughness * roughness;

    vec3 f0 = mix(YQLORA_DIELECTRIC_F0, surface.baseColor, surface.metallic);
    vec3 fresnel = fresnelSchlick(cosViewHalf, f0);
    vec3 specular = distributionGgx(cosNormalHalf, alpha) * visibilitySmith(cosNormalView, cosNormalLight, alpha)
                    * fresnel;
    vec3 diffuse = (1.0 - fresnel) * (1.0 - surface.metallic) * surface.baseColor / YQLORA_PI;

    return (diffuse + specular) * illuminance * cosNormalLight;
}

// Плавное окно до нуля на дальности, как в glTF KHR_lights_punctual.
float rangeWindow(float distanceToLight, float range)
{
    float ratio = distanceToLight / range;
    float window = clamp(1.0 - ratio * ratio * ratio * ratio, 0.0, 1.0);

    return window * window;
}

// Окружающий свет, приходящий на поверхность с нормалью normal (единичной):
// освещённость от неба, делённая на пи, то есть яркость белой рассеивающей
// поверхности. Не меньше нуля: срезанный ряд гармоник у яркого неба может
// уйти ниже.
vec3 ambientLight(vec3 normal)
{
    vec3 light = vec3(0.0);
    for (int i = 0; i < YQLORA_HARMONICS_COUNT; ++i) {
        light += texelFetch(ambientHarmonics, ivec2(i, 0), 0).rgb * harmonicsCosineBand(i) * harmonicsBasis(i, normal);
    }

    return max(light, vec3(0.0)) * frame.ambientIntensity;
}

// Затенение окружением в точке фрагмента: видимость неба и направление, по
// которому брать свет неба вместо нормали.
struct ScreenOcclusion {
    float visibility;
    vec3 ambientNormal;
};

ScreenOcclusion screenOcclusion(vec3 position, vec3 normal)
{
    ScreenOcclusion occlusion;
    occlusion.visibility = 1.0;
    occlusion.ambientNormal = normal;
#ifdef YQLORA_FRAGMENT
    // Нормаль грани - до ветвления: производные вне общего для всех пикселей
    // пути не определены.
    vec3 face = cross(dFdx(position), dFdy(position));
    vec4 texel = texelFetch(viewAmbientOcclusion, min(ivec2(gl_FragCoord.xy), textureSize(viewAmbientOcclusion, 0) - 1), 0);
    vec3 toCamera = view.cameraPosition - position;
    if (occlusionMatches(texel, length(toCamera)) && dot(face, face) > 0.0) {
        face = normalize(face) * (dot(face, toCamera) < 0.0 ? -1.0 : 1.0);
        occlusion.visibility = texel.r;
        // Изогнутая нормаль посчитана по глубине, то есть по грани без карты
        // нормалей: на нормаль поверхности переносится только её отклонение.
        // Сумма бывает нулевой (тексель края кадра): тогда нормаль как есть,
        // иначе NaN разошёлся бы светом сетки GI и свечением по кадру.
        vec3 bent = normal + octahedralDecode(texel.gb) - face;
        occlusion.ambientNormal = dot(bent, bent) > YQLORA_MIN_DISTANCE_SQUARED ? normalize(bent) : normal;
    }
#endif

    return occlusion;
}

// Свет, отражённый между стенками складки, возвращает часть затенённого:
// светлая поверхность темнеет меньше (Jimenez 2016, приближение по альбедо).
vec3 multiBounceOcclusion(float visibility, vec3 albedo)
{
    vec3 a = 2.0404 * albedo - 0.3324;
    vec3 b = -4.7951 * albedo + 0.6417;
    vec3 c = 2.7552 * albedo + 0.6903;

    return clamp(max(vec3(visibility), ((visibility * a + b) * visibility + c) * visibility), 0.0, 1.0);
}

// Затенение отражений по видимости неба: у гладкой поверхности конус
// отражения узкий и гаснет меньше, чем рассеянный свет (Lagarde, "Moving
// Frostbite to PBR", 2014).
float specularOcclusion(float cosNormalView, float visibility, float roughness)
{
    return clamp(pow(cosNormalView + visibility, exp2(-16.0 * roughness - 1.0)) - 1.0 + visibility, 0.0, 1.0);
}

// Свет неба на поверхности: рассеянный из гармоник и отражённый из куба по
// шероховатости, с поправкой на многократное отражение в шероховатом
// металле (Fdez-Aguera, 2019), иначе он темнеет. Затенение материала и
// окружения гасит оба.
vec3 environmentContribution(Surface surface, vec3 toView)
{
    float cosNormalView = max(dot(surface.normal, toView), YQLORA_MIN_COSINE);
    float roughness = max(surface.roughness, YQLORA_MIN_ROUGHNESS);
    vec3 f0 = mix(YQLORA_DIELECTRIC_F0, surface.baseColor, surface.metallic);
    vec2 scaleBias = texture(environmentBrdf, vec2(cosNormalView, roughness)).rg;
    // Френель с поправкой на шероховатость: у шероховатой край светлеет меньше.
    vec3 edge = max(vec3(1.0 - roughness), f0) - f0;
    vec3 fresnel = f0 + edge * pow(1.0 - cosNormalView, 5.0);
    vec3 singleScatter = fresnel * scaleBias.x + scaleBias.y;
    float singleEnergy = scaleBias.x + scaleBias.y;
    float multiEnergy = 1.0 - singleEnergy;
    vec3 averageFresnel = f0 + (1.0 - f0) / 21.0;
    vec3 multiScatter = singleScatter * averageFresnel / (1.0 - multiEnergy * averageFresnel);

    ScreenOcclusion screen = screenOcclusion(surface.position, surface.normal);
    float visibility = surface.occlusion * screen.visibility;
    vec3 irradiance = ambientLight(screen.ambientNormal);
    vec3 reflected = reflect(-toView, surface.normal);
    vec3 radiance = textureLod(environmentSpecular, reflected, roughness * frame.environmentMaxMip).rgb
                    * frame.ambientIntensity;
    // Внутри сетки GI свет неба заменяет отражённый сценой; шероховатые
    // отражения берут его же, гладкие - по-прежнему небо.
    vec4 bounced = giIrradianceAt(surface.position, screen.ambientNormal, toView);
    irradiance = withScreenGi(mix(irradiance, bounced.rgb, bounced.a), surface.position);
    radiance = mix(radiance, bounced.rgb, bounced.a * roughness);
    vec3 specular = singleScatter * radiance + multiScatter * multiEnergy * irradiance;
    vec3 diffuseShare = (1.0 - singleScatter - multiScatter * multiEnergy) * (1.0 - surface.metallic);
    vec3 diffuse = diffuseShare * surface.baseColor * irradiance;

    return diffuse * multiBounceOcclusion(visibility, surface.baseColor)
           + specular * specularOcclusion(cosNormalView, visibility, roughness);
}

// Свет одного источника в точке: направление к нему, освещённость в люксах
// с затуханием, но без тени, и тень отдельно (1 - не затенено).
struct LightSample {
    vec3 toLight;
    vec3 illuminance;
    float shadow;
};

// Направленный источник i кадра; первый при солнце - сквозь атмосферу и
// облака, со своими каскадами теней.
LightSample directionalLightAt(int i, Surface surface)
{
    DirectionalLight light = frame.directionalLights[i];
    LightSample result;
    result.toLight = -light.direction;
    result.illuminance = light.color;
    result.shadow = 1.0;
    if (i == 0 && frame.hasSun != 0) {
        result.illuminance *= atmosphereTransmittance(surface.position, result.toLight) * cloudShadow(surface.position);
        result.shadow = sunShadow(surface.position, surface.normal, result.toLight);
    }

    return result;
}

// Точечный или прожектор i кадра; вне дальности и конуса освещённость 0, и
// тень тогда не считается.
LightSample punctualLightAt(int i, Surface surface)
{
    PunctualLight light = frame.punctualLights[i];
    vec3 offset = light.position - surface.position;
    float distanceSquared = max(dot(offset, offset), YQLORA_MIN_DISTANCE_SQUARED);
    LightSample result;
    result.toLight = offset * inversesqrt(distanceSquared);
    float cone = clamp(dot(light.direction, -result.toLight) * light.angleScale + light.angleOffset, 0.0, 1.0);
    float attenuation = rangeWindow(sqrt(distanceSquared), light.range) * cone * cone / distanceSquared;
    result.illuminance = light.color * attenuation;
    result.shadow = attenuation > 0.0 ? punctualShadow(i, surface.position, surface.normal, light.position) : 1.0;

    return result;
}

// Конец любого освещения: свечение, дымка и туман по пути до камеры, цвет
// каскадов в отладке и экспозиция вида - готово для HDR-цели.
vec4 finishShading(vec3 color, Surface surface)
{
    color = applyAerialPerspective(color + surface.emission * emissionScale(surface.emissionExposureWeight), surface.position);
    color = applyVolumetricFog(color, surface.position);
    color *= shadowCascadeTint(surface.position);

    return vec4(exposed(color), surface.alpha);
}

// Свет на поверхности: свет неба и все источники кадра со своими тенями
// (окружающий свет тени не гасят), в нитах, без свечения, дымки и
// экспозиции. Работает и в вершинной стадии (освещённые частицы считают
// свет в вершинах, потом finishShading в пикселе).
vec3 surfaceLight(Surface surface)
{
    vec3 toView = normalize(view.cameraPosition - surface.position);
    vec3 color = environmentContribution(surface, toView);
    for (int i = 0; i < frame.directionalCount; ++i) {
        LightSample light = directionalLightAt(i, surface);
        color += lightContribution(surface, toView, light.toLight, light.illuminance * light.shadow);
    }
    for (int i = 0; i < frame.punctualCount; ++i) {
        LightSample light = punctualLightAt(i, surface);
        if (any(greaterThan(light.illuminance, vec3(0.0)))) {
            color += lightContribution(surface, toView, light.toLight, light.illuminance * light.shadow);
        }
    }

    return color;
}

// Освещённый цвет поверхности: декали объекта, surfaceLight, свечение,
// дымка и туман по пути до камеры; с экспозицией вида, готовый для
// HDR-цели. Альфа - из поверхности.
vec4 shade(Surface surface)
{
#if defined(YQLORA_IMPOSTOR_CAPTURE) && defined(YQLORA_FRAGMENT)
    return impostorCaptureResult(surface);
#elif !defined(YQLORA_SHADES_COLOR)
    return uncoloredResult(surface.alpha);
#else
    discardLodFade();
    surface.baseColor *= instanceTint();
    applyDecals(surface);
    return finishShading(surfaceLight(surface), surface);
#endif
}

#endif
