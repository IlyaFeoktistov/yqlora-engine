#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/debug/DebugRequest.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/GraphicsChoice.hpp"

#include <vector>

namespace yqlora {

class DecalSystem;

class FrameMaterials;
class GraphicsSettings;
class PostProcessSystem;
class RenderSystem;
class ResourceCache;
class Scene;
class UiDrawList;
class WindSystem;

// Части Extract (extractFrame) по тому, что они снимают со сцены. Каждая
// читает только своё; extractFrame собирает из них FrameData.

// Виды активных камер в порядке отрисовки (RenderSystem::cameras).
YQLORA_API std::vector<ViewData> extractViews(const RenderSystem& render, float aspect);

// Источники в пределах блока кадра: направленные - первые по порядку, а
// солнце (LightData::sun) - первым из них; точечные и прожекторы -
// ближайшие к camera. Если пришлось отбросить, об этом один раз на сцену
// пишется в лог.
YQLORA_API std::vector<LightData> extractLights(const RenderSystem& render, const Vec3& camera);

// Сетка GI кадра: объём GI с активным узлом, в котором camera, иначе
// первый; nullopt - объёмов нет.
YQLORA_API std::optional<GiVolumeData> extractGi(const RenderSystem& render, const Vec3& camera);

// Объёмы тумана сцены с активным узлом, не больше kMaxFogVolumes; time -
// время сцены, по нему ветер несёт клубы.
YQLORA_API std::vector<FogVolumeData> extractFogVolumes(const PostProcessSystem& system, float time);

// Декали сцены с материалом декали - компоненты и пул (pool, может не
// быть), не больше kMaxFrameDecals: самые важные по приоритету, потом
// ближние к камере.
YQLORA_API std::vector<DecalData> extractDecals(
    const RenderSystem& render,
    const DecalSystem* pool,
    FrameMaterials& materials,
    const Vec3& camera
);

// Включённые MeshRenderer на пространственных узлах с загруженным мешем: по
// DrawItem на подмеш, материалы слотов и их замены - в frame. Уровень
// детализации выбирает камера viewer (nullptr - основной уровень) по доле
// экрана, умноженной на lodDistanceScale; в полосе растворения - два
// уровня, а тени рисуют уровень на один грубее своими элементами.
YQLORA_API void extractDrawItems(
    const Scene& scene,
    FrameMaterials& materials,
    const CameraData* viewer,
    float lodDistanceScale,
    FrameData& frame
);

// Включённые Foliage на пространственных узлах: экземпляры каждого меша вида
// по уровням детализации (свой у каждого экземпляра, как у extractDrawItems,
// импостер - последним) - по DrawItem со списком кадра на меш, уровень и
// подмеш; тени - своими элементами на уровень грубее. Дальше maxDistance
// вида от viewer экземпляры не рисуются.
YQLORA_API void extractFoliage(
    const Scene& scene,
    FrameMaterials& materials,
    const CameraData* viewer,
    float lodDistanceScale,
    FrameData& frame
);

// Включённые ParticleEmitter с живыми частицами на пространственных узлах:
// по ParticleDrawItem на эмиттер, частицы - в frame.particleInstances.
YQLORA_API void extractParticles(const Scene& scene, FrameMaterials& materials, FrameData& frame);

// Включённые Terrain на пространственных узлах с загруженным ресурсом: по
// TerrainDrawItem на ландшафт, слои с текстурами, материал ландшафта; мелочь
// вокруг точки мира viewer - по DrawItem с экземплярами на готовую ячейку.
YQLORA_API void extractTerrains(const Scene& scene, FrameMaterials& materials, const Vec3& viewer, FrameData& frame);

// Настройки теней проекта в их пределах (GraphicsSettings) с выбором игрока
// поверх: тени вкл. или выкл. и качество (у High - как в проекте).
YQLORA_API ShadowSettings
shadowSettings(const GraphicsSettings& settings, const GraphicsChoice& choice = GraphicsChoice{});

// Плитки атласа теней: точечным и прожекторам с тенями из frame.lights, от
// ближайших к camera, пока хватает места (точечному - kPointShadowFaces
// плиток). Пишет LightData::firstShadowTile; кому не хватило, остаются без
// теней, об этом один раз на сцену пишется в лог. Без теней в настройках -
// ни плиток, ни теней у источников.
YQLORA_API void extractShadowTiles(const RenderSystem& render, const Vec3& camera, FrameData& frame);

// Половина угла карты теней в радианах: у точечного - грани куба (45
// градусов), у прожектора - внешний угол конуса.
YQLORA_API float shadowTileHalfFov(const LightData& light);

// Дальняя плоскость карты теней точечного и прожектора: его дальность.
YQLORA_API float shadowTileFar(const LightData& light);

// Матрица вида и проекции карты теней прожектора или грани face точечного.
YQLORA_API Mat4 shadowTileMatrix(const LightData& light, int face);

// Окружение сцены (RenderSystem::environment): материал неба и атмосфера.
// Материал неба с шейдером не неба пропускается, о нём один раз пишется в лог.
YQLORA_API EnvironmentData extractEnvironment(const RenderSystem& render, FrameMaterials& materials);

// Зоны ветра сцены для шейдеров: включённые и дующие, глобальные первыми,
// затем ближние к camera, не больше kMaxWindZones.
YQLORA_API std::vector<WindZoneData> extractWind(const WindSystem& wind, const Vec3& camera);

// Отладочные линии каналов запроса (Scene::drawDebug) в frame.debugLines.
// Сцена - уже с updateTransforms; без каналов - ничего.
YQLORA_API void extractDebugLines(Scene& scene, const DebugRequest& request, FrameData& frame);

// Интерфейс игрока сцены (UiSystem) в frame.ui: раскладывает, если
// раскладка устарела, и собирает пакеты с текстурами из ресурсов сцены.
YQLORA_API void extractUi(Scene& scene, FrameData& frame);

// Пакеты list поверх того, что уже в ui, с текстурами из resources:
// рисуется после него. Размер экрана ui - тот, в пикселях которого list.
YQLORA_API void appendUi(const UiDrawList& list, ResourceCache& resources, UiFrameData& ui);

} // namespace yqlora
