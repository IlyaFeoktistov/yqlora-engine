#pragma once

#include "yqlora/debug/DebugLines.hpp"
#include "yqlora/material/MaterialData.hpp"
#include "yqlora/material/MaterialOverrides.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/particles/ParticleEffect.hpp"
#include "yqlora/render/Atmosphere.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/render/CubeFaces.hpp"
#include "yqlora/render/Light3D.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/PostProcess.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/scene/Layers.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/ZoneShape.hpp"
#include "yqlora/shader/ShaderData.hpp"
#include "yqlora/ui/UiDrawList.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace yqlora {

struct MeshData;
struct TerrainData;
class TerrainEditLog;
struct TextureData;
class ViewPass;

struct CameraData {
    Mat4 view{1.0f};
    Mat4 projection{1.0f};
    Vec3 position{0.0f};
};

// Экспозиция и тональная компрессия вида. Вид без камеры (тесты, свои
// кадры) нейтрален: яркость как есть, без сжатия.
struct ViewExposure {
    // Множитель яркости в нитах (exposureFactor камеры).
    float factor = 1.0f;
    ToneMapping toneMapping = ToneMapping::None;
};

// Один вид кадра: камера, чем стереть перед ней и какие слои она рисует.
struct ViewData {
    CameraData camera;
    // Перед рисованием вид заливается цветом background. У видов камер
    // сцены здесь стоит очистка камеры, а новая камера по умолчанию рисует
    // за объектами небо (CameraClear::Sky).
    CameraClear clear = CameraClear::ColorAndDepth;
    // В линейном RGB, как и всё, что рисуется в HDR-цель.
    Vec4 background{0.0f, 0.0f, 0.0f, 1.0f};
    LayerMask mask = kAllLayers;
    ViewExposure exposure{};
    // Постобработка вида, уже смешанная из стека (PostProcessSystem). Вид
    // без камеры, как и его экспозиция, нейтрален: без эффектов.
    PostProcessEffects postProcess = noPostProcess();
    // Камера, через которую смотрит вид (0 - без камеры): вместе с целью
    // кадра она находит текстуры истории вида от прошлого кадра.
    NodeId cameraNode = 0;
    // Скачки камеры: изменились - склейка, история сглаживания с нуля.
    std::uint64_t cameraTeleports = 0;
    // Отладка: освещённое подкрашено цветом каскада тени солнца (красный,
    // зелёный, синий, жёлтый от ближнего к дальнему).
    bool showShadowCascades = false;
    // Проходы владельца вида поверх сцены, по порядку. Живут дольше кадра.
    std::vector<ViewPass*> passes{};
};

// Текстура материала в кадре: ресурс или, если его нет или он не
// загрузился, текстура по умолчанию поля.
struct FrameTexture {
    rhi::BindingSlot slot{};
    ResourceId id = 0;
    std::uint64_t revision = 0;
    // nullptr - рисуется fallback.
    const TextureData* data = nullptr;
    DefaultTexture fallback = DefaultTexture::White;
};

// Материал кадра вместе с его шейдером и текстурами, как их нашёл Extract:
// рендерер кэша ресурсов не читает. Материал со сломанным или пропавшим
// шейдером здесь уже заменён материалом Error.
struct FrameMaterial {
    ResourceId id = 0;
    std::uint64_t revision = 0;
    const MaterialData* data = nullptr;
    ResourceId shaderId = 0;
    std::uint64_t shaderRevision = 0;
    const ShaderData* shader = nullptr;
    // По текстурам шейдера, в его порядке.
    std::vector<FrameTexture> textures{};
};

// Замены материала у одного слота (MaterialOverrides) на этот кадр: копия
// значений и текстуры шейдера с заменами поверх текстур материала.
struct FrameOverrides {
    MaterialOverrides values{};
    std::vector<FrameTexture> textures{};
};

// Экземпляр меша (вариант шейдера YQLORA_INSTANCED): три строки аффинной
// матрицы в осях владельца элемента и линейный оттенок, на который
// умножается базовый цвет; в a - растворение уровня детализации экземпляра,
// как DrawItem::lodFade (1 - своего нет, тогда растворение элемента).
struct MeshInstance {
    Vec4 rows[3]{Vec4(1.0f, 0.0f, 0.0f, 0.0f), Vec4(0.0f, 1.0f, 0.0f, 0.0f), Vec4(0.0f, 0.0f, 1.0f, 0.0f)};
    Vec4 tint{1.0f};
};

// Экземпляр с матрицей matrix (последняя строка - 0, 0, 0, 1) и оттенком.
inline MeshInstance meshInstance(const Mat4& matrix, const Vec3& tint = Vec3(1.0f))
{
    const Mat4 rows = glm::transpose(matrix);

    return {.rows = {rows[0], rows[1], rows[2]}, .tint = Vec4(tint, 1.0f)};
}

// Один подмеш в кадре. Данные меша живут в кэше ресурсов до конца кадра.
struct DrawItem {
    static constexpr std::size_t kNoOverrides = static_cast<std::size_t>(-1);

    const MeshData* mesh = nullptr;
    // По ID и ревизии рендерер узнаёт, что его копия меша в видеопамяти устарела.
    ResourceId meshId = 0;
    std::uint64_t meshRevision = 0;
    // Диапазон индексов подмеша.
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;
    Mat4 world{1.0f};
    // Границы меша в мире: по ним Prepare отсекает невидимое.
    Bounds bounds{};
    // Индекс в FrameData::materials.
    std::size_t material = 0;
    // Индекс в FrameData::overrides или kNoOverrides.
    std::size_t overrides = kNoOverrides;
    int layer = 0;
    NodeId node = 0; // чей это меш: по нему редактор узнаёт выбранный объект
    // Скачки узла (Node3D::teleportsInHierarchy): изменились с прошлого кадра -
    // в этом кадре у меша нет движения.
    std::uint64_t teleports = 0;
    // MeshRenderer::castShadows и receiveShadows.
    bool castShadows = true;
    bool receiveShadows = true;
    // Меш со скином (MeshSkin): его матрицы костей - FrameData::skinMatrices
    // с skinOffset, skinCount штук. 0 - меш неподвижный.
    std::uint32_t skinOffset = 0;
    std::uint32_t skinCount = 0;
    // Меш экземплярами: подмеш рисуется одним вызовом на каждый экземпляр
    // списка, world - матрица владельца, bounds - вокруг всех экземпляров.
    // Список живёт у владельца до конца кадра; по instancesId и ревизии
    // видеокарта узнаёт, что её копия устарела. nullptr - один меш в world.
    const std::vector<MeshInstance>* instances = nullptr;
    std::uint64_t instancesId = 0;
    std::uint64_t instancesRevision = 0;
    // Список экземпляров только этого кадра (растительность выбирает их по
    // камере): instances указывает в него, а видеокарта получает его один
    // раз за кадр, не храня между кадрами. Общий, чтобы адрес списка не
    // достался другому, пока кадр рисуется.
    std::shared_ptr<const std::vector<MeshInstance>> frameInstances{};
    // Экземпляры сжимаются в ничто от fade.x до fade.y метров от камеры
    // главного вида (и в тенях); fade.y <= 0 - не сжимаются.
    Vec2 fade{0.0f};
    // Слот подмеша у MeshRenderer: подмеш узнаётся по нему и тогда, когда
    // уровень детализации сменился.
    std::uint32_t slot = 0;
    // Растворение уровня детализации (kLodFadeBand): пиксели делятся
    // порогами шума экрана 0..1; больше 0 - рисуются пиксели с порогом ниже
    // lodFade (уровень проявляется), меньше 0 - с порогом от -lodFade и выше
    // (уровень растворяется); 0 - все.
    float lodFade = 0.0f;
    // Только в карты теней: тени рисуют уровень грубее, чем виды, и у
    // меша с уровнями свои элементы для теней.
    bool shadowOnly = false;
};

// Слой ландшафта в кадре (TerrainLayerData) с его текстурами; ресурса нет
// или текстуры нет - текстура по умолчанию.
struct FrameTerrainLayer {
    ResourceId id = 0;
    std::uint64_t revision = 0;
    float tiling = 1.0f;
    bool triplanar = false;
    FrameTexture albedo{.fallback = DefaultTexture::White};
    FrameTexture normal{.fallback = DefaultTexture::Normal};
    FrameTexture mask{.fallback = DefaultTexture::White};
};

// Ландшафт в кадре (Terrain). Карты живут в кэше ресурсов или у компонента
// до конца кадра; по ревизиям рендерер узнаёт, что его копия в видеопамяти
// устарела.
struct TerrainDrawItem {
    const TerrainData* data = nullptr;
    ResourceId id = 0;
    std::uint64_t revision = 0;
    // Правки из кода (Terrain::edits): по ним копия в видеопамяти догоняет
    // данные областями; nullptr - правок нет.
    const TerrainEditLog* edits = nullptr;
    std::uint64_t editRevision = 0;
    // Из осей ландшафта в мир.
    Mat4 world{1.0f};
    // Индекс в FrameData::materials (материал с шейдером ландшафта).
    std::size_t material = 0;
    // По каналам весов, как TerrainSettings::layers.
    std::vector<FrameTerrainLayer> layers{};
    float lodDistance = 0.0f;
    // Допуск формы вдали, пиксели (Terrain::lodError).
    float lodError = 0.0f;
    bool castShadows = true;
    int layer = 0;
    NodeId node = 0;
};

// Частица для шейдера (входы экземпляра particles.glsl): положение и
// размер, линейный цвет с непрозрачностью, скорость и поворот в
// радианах, номер кадра и доля прожитого. Положение и скорость - в
// пространстве частиц эмиттера.
struct ParticleInstance {
    Vec4 positionSize{0.0f};
    Vec4 color{1.0f};
    Vec4 velocityRotation{0.0f};
    Vec4 frameLife{0.0f};
};

// Эмиттер частиц в кадре: его частицы - диапазон FrameData::particleInstances.
struct ParticleDrawItem {
    // Индекс в FrameData::materials (материал с шейдером частиц).
    std::size_t material = 0;
    // Индекс в FrameData::overrides (картинка эффекта) или DrawItem::kNoOverrides.
    std::size_t overrides = DrawItem::kNoOverrides;
    ParticleRender render = ParticleRender::Billboard;
    // Меш частицы при render == Mesh; nullptr - эмиттер не рисуется.
    const MeshData* mesh = nullptr;
    ResourceId meshId = 0;
    std::uint64_t meshRevision = 0;
    // Из пространства частиц в мир.
    Mat4 model{1.0f};
    // Границы живых частиц в мире: по ним Prepare отсекает невидимое.
    Bounds bounds{};
    // Столбцы и строки кадров текстуры (SpriteSheet).
    Vec2 sheetGrid{1.0f};
    float stretch = 0.0f;
    std::uint32_t firstInstance = 0;
    std::uint32_t instanceCount = 0;
    int layer = 0;
    NodeId node = 0;
};

// Источник света в мире, готовый для шейдера.
struct LightData {
    LightKind kind = LightKind::Directional;
    Vec3 position{0.0f};
    // Куда свет идёт, единичный: ось -Z узла.
    Vec3 direction{0.0f, 0.0f, -1.0f};
    // Линейный цвет, умноженный на интенсивность: люксы у направленного,
    // канделы у точечного и прожектора.
    Vec3 color{1.0f};
    // У точечного и прожектора.
    float range = 0.0f;
    // У прожектора: косинусы внутреннего и внешнего угла от оси.
    float cosInner = 1.0f;
    float cosOuter = 1.0f;
    // Солнце сцены: направленный, первый в FrameData::lights.
    bool sun = false;
    // Тени: у направленного их даёт только солнце (каскады), у точечного и
    // прожектора - плитки атласа (FrameData::shadowTiles), если хватило места.
    ShadowMode shadows = ShadowMode::None;
    float shadowStrength = 1.0f;
    float shadowSoftness = 1.0f;
    // В текселях карты (Light3D::shadowBias).
    float shadowBias = 0.0f;
    float shadowNormalBias = 0.0f;
    // Множитель света в объёмном тумане (Light3D::volumetric).
    float volumetric = 1.0f;
    // Размер источника: у направленного - угловой радиус в радианах, у
    // точечного и прожектора - радиус в метрах.
    float sourceSize = 0.0f;
    // Первая плитка в FrameData::shadowTiles; -1 - теней в атласе нет.
    int firstShadowTile = -1;
};

// Объём тумана кадра (FogVolume): где он и чем сгущает объёмный туман.
struct FogVolumeData {
    // Из мира в оси узла и обратно: форма задана в осях узла, а край - в
    // метрах мира, как у zoneWeight.
    Mat4 worldToLocal{1.0f};
    Mat4 localToWorld{1.0f};
    ZoneShape shape;
    float density = 0.0f;
    // Линейный.
    Vec3 albedo{1.0f};
    float noiseScale = 1.0f;
    float noiseStrength = 0.0f;
    // Насколько ветер унёс клубы к этому кадру, метры (мир).
    Vec3 noiseOffset{0.0f};
};

// Зон ветра в кадре (блок Frame): глобальные, затем ближние к камере.
inline constexpr std::size_t kMaxWindZones = 8;

// Зона ветра кадра (WindZone) со всем, что нужно шейдеру повторить
// WindZone::velocityAt (wind.glsl).
struct WindZoneData {
    // Мировая матрица узла и обратная: форма и оси ветра - в осях узла.
    Mat4 localToWorld{1.0f};
    Mat4 worldToLocal{1.0f};
    ZoneShape shape;
    float speed = 0.0f;
    bool radial = false;
    float turbulence = 0.0f;
    float turbulenceScale = 1.0f;
    float gustStrength = 0.0f;
    float gustFrequency = 0.0f;
    float gustScale = 1.0f;
    int seed = 0;
};

// Декалей в кадре: больше - самые важные по приоритету, потом ближние к
// камере.
inline constexpr std::size_t kMaxFrameDecals = 8192;

// Сетка декалей кадра (DecalGrid.hpp): по ячейкам мира номера декалей
// FrameData::decals, которые их задевают.
struct DecalGridData {
    // Начало и число номеров каждой корзины, затем сами номера по порядку
    // наложения; раскладка - в DecalGrid.hpp.
    std::vector<std::uint32_t> cells;
    // Меняется вместе с cells: по нему рендерер решает, загружать ли сетку
    // заново.
    std::uint64_t key = 0;
};

// Декаль кадра (Decal): коробка проекции и материал.
struct DecalData {
    // Из мира в коробку декали -0.5..0.5 по осям (размер уже учтён).
    Mat4 worldToDecal{1.0f};
    // Границы коробки в мире: по ним декаль ложится в ячейки сетки.
    Bounds bounds{};
    // Индекс в FrameData::materials.
    std::size_t material = 0;
    float opacity = 1.0f;
    float angleFade = 0.0f;
    int priority = 0;
    LayerMask layers = kAllLayers;
};

// Сетка проб GI кадра (GiVolume): где пробы и как их обновлять.
struct GiVolumeData {
    // Узел объёма: по нему рендерер держит атлас проб между кадрами.
    NodeId node = 0;
    // Проба (0, 0, 0) и шаг между пробами по осям мира, метры.
    Vec3 origin{0.0f};
    Vec3 spacing{1.0f};
    // Проб по осям, не меньше 2.
    IVec3 counts{2};
    float intensity = 1.0f;
    int probesPerFrame = 1;
    // GiVolume::refreshSeconds; 0 - probesPerFrame каждый кадр.
    float refreshSeconds = 0.0f;
    bool multipleBounces = true;
    // Экранная часть (GiVolume::screenIntensity, screenRadius).
    float screenIntensity = 0.0f;
    float screenRadius = 0.0f;
};

// Проб в сетке не больше: дальше шаг растёт.
inline constexpr int kMaxGiProbes = 4096;

// Объёмов тумана в кадре не больше: столько их берёт блок Fog.
inline constexpr std::size_t kMaxFogVolumes = 16;

// Каскадов у солнца не больше: их карта - 2 x 2 каскада.
inline constexpr int kMaxShadowCascades = 4;
inline constexpr int kShadowCascadeColumns = 2;
// Атлас теней точечных и прожекторов - 4 x 4 плитки; точечный занимает
// шесть (грань куба на плитку), прожектор - одну.
inline constexpr int kShadowAtlasColumns = 4;
inline constexpr int kMaxShadowTiles = kShadowAtlasColumns * kShadowAtlasColumns;
inline constexpr int kPointShadowFaces = kCubeFaceCount;
// Ближняя плоскость карт теней точечных и прожекторов, в метрах.
inline constexpr float kShadowNearPlane = 0.05f;
// Пределы настроек теней: отсчётов фильтра и ширины полутени в метрах.
inline constexpr int kMaxShadowSamples = 64;
inline constexpr float kMinShadowPenumbra = 0.01f;
inline constexpr float kMaxShadowPenumbra = 50.0f;

// Настройки теней кадра (GraphicsSettings), уже в своих пределах.
struct ShadowSettings {
    bool enabled = true;
    float distance = 100.0f;
    int cascades = kMaxShadowCascades;
    int cascadeSize = 2048;
    int atlasSize = 4096;
    int blockerSamples = 16;
    int filterSamples = 32;
    // Метры.
    float maxPenumbra = 3.0f;
};

// Плитка атласа теней: карта прожектора или грань куба точечного.
struct ShadowTile {
    Mat4 viewProjection{1.0f};
    // Источник в FrameData::lights.
    std::size_t light = 0;
};

// Текстуры постобработки главного вида, как их нашёл Extract: грязь на
// объективе и лучи бликов. Без ресурса - чёрная текстура (эффекта нет).
struct ColorLutData;

// Свой эффект главного вида (PostProcessEffect), как его нашёл Extract.
struct FramePostEffect {
    // В FrameData::materials, шейдер с post.glsl.
    std::size_t material = 0;
    PostEffectPoint point = PostEffectPoint::AfterToneMap;
    int order = 0;
    float intensity = 1.0f;
};

// Таблица .cube цветокоррекции кадра, как её нашёл Extract; data - nullptr,
// если таблицы нет.
struct FrameColorLut {
    ResourceId id = 0;
    std::uint64_t revision = 0;
    const ColorLutData* data = nullptr;
};

struct PostProcessTextures {
    FrameTexture lensDirt{.fallback = DefaultTexture::Black};
    FrameTexture starburst{.fallback = DefaultTexture::Black};
    FrameColorLut colorLut{};
};

// Окружение кадра (узел Environment): небо, свет неба и атмосфера. Без
// окружения - ни неба, ни света неба, ни атмосферы.
struct EnvironmentData {
    // Материал неба в FrameData::materials; nullopt - неба нет.
    std::optional<std::size_t> sky{};
    // Замены материала неба в FrameData::overrides (облака, ветер из кода).
    std::size_t skyOverrides = DrawItem::kNoOverrides;
    // Чем светит небо: материал неба, который рисуется в куб для освещения
    // (у источника Sky - сам sky, у Gradient и Color - встроенный градиент),
    // и его замены в FrameData::overrides. nullopt - света неба нет.
    std::optional<std::size_t> ambientSky{};
    std::size_t ambientOverrides = DrawItem::kNoOverrides;
    float ambientIntensity = 1.0f;
    Atmosphere atmosphere{.enabled = false};
};

// Отладочные линии кадра (DebugDraw и отладка подсистем), цвета - уже в
// линейном RGB. Две вершины - отрезок. Рисуются в каждом виде кадра после
// прозрачного, без экспозиции: цвет на экране - тот, что задали, с
// поправкой только на тональную компрессию.
struct DebugLineData {
    std::vector<DebugVertex> tested;
    // Без теста глубины: поверх всего.
    std::vector<DebugVertex> overlay;

    bool empty() const
    {
        return tested.empty() && overlay.empty();
    }
};

// Пакет интерфейса игрока в кадре: его текстура (FrameTexture::slot не
// нужен) и вершины UiFrameData::vertices.
struct UiBatchData {
    FrameTexture texture{};
    // В пикселях экрана интерфейса (UiFrameData::screenSize); nullopt - без обрезки.
    std::optional<Rect> clip{};
    // См. UiDrawBatch::distanceField.
    bool distanceField = false;
    std::uint32_t firstVertex = 0;
    std::uint32_t vertexCount = 0;
};

// Интерфейс игрока кадра (extractUi): рисуется последним, поверх итоговой
// картинки в sRGB. Вершины - в пикселях экрана размера screenSize; цель
// другого размера получает их растянутыми.
struct UiFrameData {
    std::vector<UiVertex> vertices;
    std::vector<UiBatchData> batches;
    Vec2 screenSize{0.0f};

    bool empty() const
    {
        return batches.empty();
    }
};

// Сколько источников шейдер видит за кадр (массивы блока Frame).
inline constexpr std::size_t kMaxDirectionalLights = 4;
inline constexpr std::size_t kMaxPunctualLights = 32;

// Всё, что рендереру нужно знать о кадре. Данные собирает extractFrame,
// рендерер их рисует: виды по очереди, у каждого свои очистка и маска.
// Дерево узлов до бэкенда не доходит.
struct FrameData {
    // Время игры сцены, секунды (GameTime::elapsed): часы шейдеров.
    float time = 0.0f;
    // То же без шкалы времени игры (GameTime::unscaledElapsed).
    float unscaledTime = 0.0f;
    // time прошлого кадра: по нему векторы движения видят, где была
    // вершина, которую двигает время (ветер).
    float previousTime = 0.0f;
    // Настоящие секунды с прошлого кадра (без шкалы времени игры и паузы):
    // за них привыкает автоэкспозиция. Окно редактора, где сцена стоит,
    // ставит время своего кадра.
    float deltaTime = 0.0f;
    std::vector<ViewData> views;
    std::vector<DrawItem> drawItems;
    // Матрицы костей мешей со скином подряд, у каждого свой кусок
    // (DrawItem::skinOffset): из пространства меша в пространство меша по
    // позе костей, как их ждёт блок Skin.
    std::vector<Mat4> skinMatrices;
    // Материалы, которыми рисуются drawItems, каждый один раз.
    std::vector<FrameMaterial> materials;
    std::vector<FrameOverrides> overrides;
    std::vector<ParticleDrawItem> particles;
    std::vector<ParticleInstance> particleInstances;
    std::vector<TerrainDrawItem> terrains;
    // Не больше kMaxDirectionalLights направленных и kMaxPunctualLights
    // точечных и прожекторов вместе.
    std::vector<LightData> lights;
    // Не больше kMaxFogVolumes, в порядке входа в сцену.
    std::vector<FogVolumeData> fogVolumes;
    // Не больше kMaxWindZones.
    std::vector<WindZoneData> windZones;
    // Не больше kMaxFrameDecals, самые важные.
    std::vector<DecalData> decals;
    // Какие декали в какой ячейке мира (DecalGrid.hpp).
    DecalGridData decalGrid;
    // Сетка GI: объём, в котором камера первого вида, иначе первый; nullopt -
    // GI нет.
    std::optional<GiVolumeData> gi;
    EnvironmentData environment;
    PostProcessTextures postProcessTextures;
    // Свои эффекты главного вида с долей больше 0, по порядку.
    std::vector<FramePostEffect> postEffects;
    ShadowSettings shadows{};
    // Доля размера цели, в которой рисуется сцена (GraphicsChoice), и
    // резкость после растягивания FSR 1. Кадр с проходами владельца вида
    // (окно сцены в редакторе) рисуется в полном размере: их глубина -
    // глубина итоговой цели.
    float renderScale = 1.0f;
    float sharpness = 0.0f;
    // Не больше kMaxShadowTiles; плитка i - место i атласа (по строкам).
    std::vector<ShadowTile> shadowTiles;
    // Пусто, пока кадр не попросил отладку (extractDebugLines).
    DebugLineData debugLines;
    // Пусто, пока кадр не попросил интерфейс (extractUi).
    UiFrameData ui;
};

// Точка, от которой исчезают экземпляры мешей (DrawItem::fade) во всех
// видах и тенях кадра: камера главного (первого) вида.
inline Vec3 fadeCameraOf(const FrameData& frame)
{
    return frame.views.empty() ? Vec3(0.0f) : frame.views.front().camera.position;
}

} // namespace yqlora
