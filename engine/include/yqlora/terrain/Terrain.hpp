#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/terrain/TerrainRegion.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace yqlora {

struct TerrainData;
class TerrainEditLog;
enum class TerrainMapKind : std::uint8_t;

// Дальность самого мелкого уровня по умолчанию, метры: дальше каждый
// уровень вдвое грубее и вдвое дальше.
inline constexpr float kDefaultTerrainLodDistance = 32.0f;
inline constexpr float kMinTerrainLodDistance = 1.0f;
// Насколько форма земли вдали может отойти от полной сетки высот, пиксели
// экрана: грубый уровень не подходит к камере ближе, чем его ошибку видно.
inline constexpr float kDefaultTerrainLodError = 1.0f;
inline constexpr float kMinTerrainLodError = 0.1f;

// Ландшафт: рисует ресурс .yterrain (высоты, слои, дыры) в осях узла -
// угол ландшафта в узле, сторона вдоль +X и +Z. Вблизи камеры сетка мелкая,
// вдали грубее (уровни детализации без щелей и скачков), материал с
// шейдером ландшафта (terrain.glsl) смешивает слои по их весам.
//
// Запросы и правки - в осях мира (x и z), для стоящего ландшафта: узел
// повёрнут только вокруг Y. Правки из кода меняют копию данных у этого
// компонента - файл и другие ландшафты на том же ресурсе их не видят; в
// том же кадре их получают картинка и столкновения (TerrainCollider).
class YQLORA_API Terrain final : public Component {
public:
    YQLORA_TYPE(Terrain, Component)

    Terrain();
    ~Terrain() override;

    Ref<TerrainAsset> data{};
    // Пусто - встроенный материал ландшафта.
    Ref<MaterialAsset> material{};
    float lodDistance = kDefaultTerrainLodDistance;
    float lodError = kDefaultTerrainLodError;
    bool castShadows = true;

    // Высота земли под точкой мира, метры; вне ландшафта или без данных -
    // nullopt. Дыры не учитываются (holeAt).
    std::optional<float> heightAt(float x, float z) const;
    // Нормаль земли под точкой, та же, что у столкновений.
    std::optional<Vec3> normalAt(float x, float z) const;
    // Веса слоёв под точкой, 0..1 по порядку слоёв ресурса: из чего земля
    // под ногой (звук шагов, следы). Вне ландшафта - пусто.
    std::vector<float> layerWeightsAt(float x, float z) const;
    // Слой с наибольшим весом под точкой - тот, чей физический материал у
    // столкновений; -1 - вне ландшафта или слоёв нет.
    int layerAt(float x, float z) const;
    // В дыре ли точка: там нет ни земли, ни столкновений.
    bool holeAt(float x, float z) const;

    // Попадание луча мира в землю (мимо дыр): точка, нормаль и расстояние.
    struct Hit {
        Vec3 point{0.0f};
        Vec3 normal{0.0f, 1.0f, 0.0f};
        float distance = 0.0f;
    };

    // Луч origin + direction * t до maxDistance; без физики, по данным,
    // поэтому годится и в редакторе. nullopt - мимо.
    std::optional<Hit> raycast(const Vec3& origin, const Vec3& direction, float maxDistance) const;

    // Где править из кода: отсчёты сетки высот (или тексели карты весов)
    // в квадрате мира со стороной 2 * radius вокруг (x, z), обрезанные по
    // карте; nullopt - квадрат мимо ландшафта или ресурса нет.
    std::optional<TerrainRegion> heightRegionAround(float x, float z, float radius) const;
    std::optional<TerrainRegion> weightRegionAround(float x, float z, float radius) const;
    // Точка мира отсчёта сетки высот: его место и высота; nullopt - вне
    // карты или ресурса нет.
    std::optional<Vec3> heightSamplePosition(int x, int z) const;
    // Точка мира на земле посередине текселя карты весов.
    std::optional<Vec3> weightTexelPosition(int x, int z) const;
    // То же для карт плотности мелочи (их сетка - detailResolution).
    std::optional<TerrainRegion> detailRegionAround(float x, float z, float radius) const;
    std::optional<Vec3> detailTexelPosition(int x, int z) const;

    // Правки из кода (воронки, копание, выжженная трава); строки области
    // вдоль +X осей ландшафта. false - области нет в карте или значений не
    // width * height, тогда ничего не меняется. Высоты в метрах -
    // в отсчётах сетки высот (resolution + 1 на сторону).
    bool setHeights(const TerrainRegion& region, std::span<const float> heights);
    // Вес слоя layer 0..1 в текселях карты весов; остальные слои делят
    // остаток в прежней пропорции.
    bool setLayerWeights(int layer, const TerrainRegion& region, std::span<const float> weights);
    // Плотность вида мелочи kind 0..1 в текселях его карты (трава выжжена
    // или скошена).
    bool setDetailDensity(int kind, const TerrainRegion& region, std::span<const float> densities);
    // Не 0 - дыра, в отсчётах сетки высот.
    bool setHoles(const TerrainRegion& region, std::span<const std::uint8_t> holes);

    // Данные, которые рисуются и сталкиваются: копия с правками из кода или
    // сам ресурс; nullptr - ресурса нет.
    const TerrainData* terrainData() const;
    // Ревизия ресурса под данными (0 - ресурса нет): другая - копии карт
    // (видеопамять, столкновения) делаются заново.
    std::uint64_t dataRevision() const;
    // Правки из кода: по нему копии карт догоняют данные областями.
    const TerrainEditLog& edits() const;

protected:
    void onEnterScene() override;
    void onExitScene() override;

private:
    struct Edited;

    // Копия для правки: создаётся при первой правке из текущего ресурса;
    // nullptr - ресурса нет.
    TerrainData* editableData();
    // Точка мира на земле посередине текселя (x, z) карты map.
    std::optional<Vec3> texelPosition(TerrainMapKind map, int x, int z) const;
    // Точка мира в осях ландшафта (x и z) и обратно.
    std::optional<Vec2> localOf(float x, float z) const;

    std::unique_ptr<Edited> m_edited;
};

} // namespace yqlora
