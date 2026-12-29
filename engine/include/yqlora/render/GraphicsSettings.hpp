#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/project/SettingsSection.hpp"
#include "yqlora/render/DecalSystem.hpp"
#include "yqlora/render/GraphicsApi.hpp"
#include "yqlora/render/PostProcess.hpp"

namespace yqlora {

class EngineServices;

// Пределы масштаба рендера: меньше половины FSR 1 уже не вытягивает.
inline constexpr float kMinRenderScale = 0.5f;
inline constexpr float kMaxRenderScale = 1.0f;
// Пределы множителя дальности уровней детализации.
inline constexpr float kMinLodDistanceScale = 0.25f;
inline constexpr float kMaxLodDistanceScale = 4.0f;
// Резкость RCAS по умолчанию: заметно чётче растянутого кадра без звона на краях.
inline constexpr float kDefaultSharpness = 0.8f;

// Раздел Graphics настроек проекта. Применяется сразу: смена API пересоздаёт
// только рендер (окно, если API нужно другое, рендерер, отрисовку
// интерфейса), а не всё приложение; vsync переключается без пересоздания.
class YQLORA_API GraphicsSettings final : public SettingsSection {
public:
    YQLORA_TYPE(GraphicsSettings, SettingsSection)

    GraphicsApi windowsApi = GraphicsApi::OpenGL;
    GraphicsApi linuxApi = GraphicsApi::OpenGL;
    // Не рисовать кадры быстрее, чем обновляется экран.
    bool vsync = true;

    // Тени вообще: выключено - ни карт теней, ни их проходов, у всех
    // источников как ShadowMode::None.
    bool shadows = true;
    // Дальше этого расстояния от камеры в метрах солнце теней не даёт.
    float shadowDistance = 100.0f;
    // Каскадов у солнца (1..kMaxShadowCascades): больше - резче вблизи и
    // дальше, но дороже.
    int shadowCascades = 4;
    // Сторона карты одного каскада и всего атласа теней точечных и
    // прожекторов в текселях.
    int shadowCascadeSize = 2048;
    int shadowAtlasSize = 4096;
    // Отсчёты поиска заслоняющих и фильтра мягкой тени: больше - глаже
    // полутень, но дороже.
    int shadowBlockerSamples = 16;
    int shadowFilterSamples = 32;
    // Предел ширины полутени в метрах: и ограничение мягкости, и область
    // поиска заслоняющих. В метрах, а не в текселях: вид тени не зависит от
    // размера карт и каскада, цену задают только числа отсчётов.
    float shadowMaxPenumbra = 3.0f;

    // Доля размера окна, в которой рисуется сцена (kMinRenderScale..1):
    // меньше - быстрее; до окна кадр растягивает AMD FSR 1. Интерфейс игрока
    // всегда в полном размере.
    float renderScale = 1.0f;
    // Резкость после растягивания (0..1), только при renderScale меньше 1.
    float sharpness = kDefaultSharpness;

    // Множитель размера мешей на экране при выборе уровня детализации:
    // больше 1 - подробные уровни держатся дальше (дороже), меньше 1 -
    // грубые наступают ближе (дешевле).
    float lodDistanceScale = 1.0f;

    // Недолгих декалей из пула (DecalSystem::spawn) сразу: сверх этого самые
    // старые гаснут.
    int maxDecals = kDefaultMaxDecals;

    // Постобработка по умолчанию: под настройками камер и объёмами.
    PostProcessEffects postProcess;

    // API для системы, на которой работает программа.
    GraphicsApi currentPlatformApi() const;
};

// Раздел Graphics открытого проекта, а без проекта - значения по умолчанию.
YQLORA_API const GraphicsSettings& graphicsSettingsOf(const EngineServices& services);

} // namespace yqlora
