#pragma once

#include "yqlora/editor/TerrainBrushes.hpp"
#include "yqlora/math/Ray.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/scene/ObjectId.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace yqlora {
class Node3D;
class Terrain;
class TerrainFileWriter;
struct TerrainData;
struct TerrainSettings;
} // namespace yqlora

namespace yqlora::editor {

class EditorSession;
struct SnapSettings;

// Плитка одной карты ландшафта (номер карты по terrainMaps) - для отмены.
struct TerrainTileBytes {
    int map = 0;
    int tile = 0;
    std::vector<std::uint8_t> before;
    std::vector<std::uint8_t> after;
};

// Плитки одного ресурса ландшафта до и после правки.
struct TerrainResourceTiles {
    ResourceId resource = 0;
    std::vector<TerrainTileBytes> tiles{};
};

// Кисти панели "Ландшафт" по выбранному ландшафту. Штрих правит копии
// данных у компонентов Terrain (картинка и столкновения догоняют его
// областями) всех ландшафтов-файлов под кистью, а до первой правки каждой
// плитки запоминает её. Общие отсчёты на стыке соседних ландшафтов после
// каждого мазка сводятся (stitch): при одной сетке - к среднему, иначе
// мелкая сетка встаёт на грубую. Конец штриха - одна правка в истории:
// данные уходят в кэш ресурсов и в файлы .yterrain (пережимаются только
// изменённые плитки), отмена возвращает запомненные плитки. Во время игры
// кистей нет.
class TerrainEditing {
public:
    explicit TerrainEditing(EditorSession& session);
    ~TerrainEditing();

    TerrainEditing(const TerrainEditing&) = delete;
    TerrainEditing& operator=(const TerrainEditing&) = delete;

    // Кисти включены: окно сцены рисует кистью вместо выбора щелчком.
    bool active = false;
    // Кадр интерфейса, в котором окно кисти последний раз было видно. Кисть
    // выбрана (active), но работает, только пока окно видно: ушли на другую
    // вкладку - окно сцены снова выбирает щелчком, вернулись - та же кисть.
    int panelFrame = -1;
    TerrainTool tool = TerrainTool::Raise;
    // brush.stamp сюда не пишут: его делает штрих из stampTexture.
    TerrainBrush brush;
    // Текстура штампа кисти; 0 - кисть круглая.
    ResourceId stampTexture = 0;

    // Шум кисти Noise (.ynoise); 0 - кисть ничего не меняет.
    ResourceId noise = 0;

    // Шум из ресурса noise (заново, когда ресурс или его ревизия сменились);
    // nullptr - шума нет или он не загрузился.
    std::shared_ptr<const Noise> brushNoise();

    // Маска штампа из stampTexture (заново, когда текстура или её ревизия
    // сменились); nullptr - штампа нет или текстура не загрузилась.
    std::shared_ptr<const TerrainStamp> stamp();

    // Ландшафт, который правят кисти: Terrain на выбранном узле, чей ресурс -
    // свой файл проекта. nullptr - править нечего (или идёт игра).
    Terrain* target() const;
    // Точка земли под лучом мира у target.
    std::optional<Vec3> pointUnder(const Ray& ray) const;

    // Штрих по target с первым мазком в точке мира world: выравнивание берёт
    // высоту под ней. false - править нечего.
    bool beginStroke(const Vec3& world);
    // Мазок в точке world за seconds секунд.
    void continueStroke(const Vec3& world, float seconds);
    // Штрих в историю; false - штриха не было или он ничего не поменял.
    bool endStroke();
    bool stroking() const
    {
        return m_stroke.has_value();
    }

    // Запас вокруг дыр по мешам, метры.
    float holeMargin = 0.0f;
    // Есть ли меши в выделенных ветках (кроме ландшафтов) - для дыр по мешам.
    bool selectionHasMeshes() const;
    // Дыры по мешам выделенных веток во всех ландшафтах-файлах под ними:
    // cut - вырезать там, где меши проходят сквозь землю, иначе засыпать всё
    // под ними (meshHoleTerrain). Одна правка; false - ничего не поменялось.
    bool holesByMeshes(bool cut);

    // Карты ресурса id из файлов и в файлы (TerrainImages): высоты - PNG 16
    // бит или RAW, вес слоя - PNG 8 бит. Ввод - одна правка в истории.
    // false и причина в error.
    bool importHeights(ResourceId id, const std::filesystem::path& file, std::string& error);
    bool exportHeights(ResourceId id, const std::filesystem::path& file, std::string& error);
    bool importWeights(ResourceId id, int layer, const std::filesystem::path& file, std::string& error);
    bool exportWeights(ResourceId id, int layer, const std::filesystem::path& file, std::string& error);

    // Новые настройки ресурса id (слои, размеры, диапазон высот): карты
    // пересчитываются (resizeTerrain), данные идут в кэш и в файл. Как
    // правки ресурсов в инспекторе - без истории. false - не годятся или
    // ресурс не правится.
    bool changeSettings(ResourceId id, const TerrainSettings& settings);

    // Данные ресурса - в кэш и в файл; плитки - на места (отмена и повтор
    // штриха). false - ресурс не загружен или файл не записался.
    bool applyTiles(const TerrainResourceTiles& tiles, bool after);

private:
    // Часть штриха - один ресурс (через один компонент на нём).
    struct Part {
        NodeId node = 0;
        ComponentId terrain = 0;
        ResourceId resource = 0;
        // Высоты без округления до 16 бит - пока идёт штрих лепки.
        std::optional<TerrainHeightField> heights{};
        // Плитки до штриха по (карта, плитка).
        std::map<std::pair<int, int>, std::vector<std::uint8_t>> before{};
    };

    struct Stroke {
        // Высота мира под началом штриха - для выравнивания.
        float flattenHeight = 0.0f;
        std::vector<Part> parts{};
    };

    bool write(ResourceId id, const TerrainData& data);
    // Ландшафты, которые правят кисти: включённые, с файлом проекта, по
    // одному на ресурс (выбранный - первым).
    std::vector<Terrain*> editableTerrains() const;
    Terrain* terrainOf(const Part& part) const;
    Part& partOf(Terrain& terrain);
    TerrainHeightField& heightsOf(Part& part, const TerrainData& data);
    void remember(Part& part, const TerrainData& data, int map, const TerrainRegion& region);
    // Высоты сетки части в области - в копию у компонента.
    void pushHeights(Part& part, Terrain& terrain, const TerrainRegion& region);
    // Общие отсчёты стыков в области edited части - заодно с соседями.
    void stitch(std::size_t part, const TerrainRegion& edited);
    // Правка ресурса целиком (ввод карт) - одна правка в истории.
    bool replaceData(ResourceId id, const TerrainData& data);

    EditorSession& m_session;
    std::optional<Stroke> m_stroke;
    // Своя картина капель у каждого мазка.
    std::uint32_t m_dabs = 0;
    struct StampCache {
        ResourceId texture = 0;
        std::uint64_t revision = 0;
        std::shared_ptr<const TerrainStamp> stamp;
    };
    StampCache m_stamp;
    struct NoiseCache {
        ResourceId noise = 0;
        std::uint64_t revision = 0;
        std::shared_ptr<const Noise> value;
    };
    NoiseCache m_noise;
    // По ресурсу: писатель помнит сжатые плитки прошлой записи.
    std::map<ResourceId, std::unique_ptr<TerrainFileWriter>> m_writers;
};

// Карты плотности data под её настройки мелочи из old: вид с тем же мешем
// и материалом (иначе на том же месте списка) берёт свою прежнюю карту,
// растянутую по ближнему текселю, новый вид - пустую.
void resampleDensities(const TerrainData& old, TerrainData& data);

// Карты ландшафта под новые настройки settings: высоты - по прямой между
// отсчётами в новых сетке и диапазоне, дыры - ближайший отсчёт, веса -
// ближайший тексель; новый слой пуст (первый слой у ландшафта без слоёв -
// полный), убранный слой отдаёт вес остальным; плотности мелочи - по
// resampleDensities. Размер в метрах карты не
// меняет. false и причина в error, если настройки не годятся.
bool resizeTerrain(TerrainData& data, const TerrainSettings& settings, std::string& error);

// Новый узел "Terrain" с Terrain и TerrainCollider и новым файлом
// Terrain.yterrain в папке сцены (по умолчанию - корень проекта): ровная
// земля на высоте 0, середина там, куда смотрит окно сцены (dropPoint).
// Одна правка; узел выбирается. nullptr - файл не создался.
Node3D* createTerrain(EditorSession& session, const SnapSettings& snap);

} // namespace yqlora::editor
