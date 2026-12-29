#pragma once

#include "yqlora/editor/TerrainBrushes.hpp"
#include "yqlora/math/Ray.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/scene/ObjectId.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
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

// Кисти панели "Ландшафт" по выбранному ландшафту. Штрих правит копию
// данных у компонента Terrain (картинка и столкновения догоняют его
// областями), а до первой правки каждой плитки запоминает её. Конец
// штриха - одна правка в истории: данные уходят в кэш ресурсов и в файл
// .yterrain (пережимаются только изменённые плитки), отмена возвращает
// запомненные плитки. Во время игры кистей нет.
class TerrainEditing {
public:
    explicit TerrainEditing(EditorSession& session);
    ~TerrainEditing();

    TerrainEditing(const TerrainEditing&) = delete;
    TerrainEditing& operator=(const TerrainEditing&) = delete;

    // Кисти включены: окно сцены рисует кистью вместо выбора щелчком.
    bool active = false;
    TerrainTool tool = TerrainTool::Raise;
    // brush.stamp сюда не пишут: его делает штрих из stampTexture.
    TerrainBrush brush;
    // Текстура штампа кисти; 0 - кисть круглая.
    ResourceId stampTexture = 0;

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

    // Новые настройки ресурса id (слои, размеры, диапазон высот): карты
    // пересчитываются (resizeTerrain), данные идут в кэш и в файл. Как
    // правки ресурсов в инспекторе - без истории. false - не годятся или
    // ресурс не правится.
    bool changeSettings(ResourceId id, const TerrainSettings& settings);

    // Данные ресурса id - в кэш и в файл; плитки - на места (отмена и повтор
    // штриха). false - ресурс не загружен или файл не записался.
    bool applyTiles(ResourceId id, const std::vector<TerrainTileBytes>& tiles, bool after);

private:
    bool write(ResourceId id, const TerrainData& data);
    void remember(const TerrainData& data, int map, const TerrainRegion& region);
    Vec2 toLocal(const Terrain& terrain, const Vec3& world) const;

    struct Stroke {
        NodeId node = 0;
        ComponentId terrain = 0;
        ResourceId resource = 0;
        float flattenHeight = 0.0f;
        // Высоты без округления до 16 бит - пока идёт штрих лепки.
        std::optional<TerrainHeightField> heights{};
        // Плитки до штриха по (карта, плитка).
        std::map<std::pair<int, int>, std::vector<std::uint8_t>> before;
    };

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
    // По ресурсу: писатель помнит сжатые плитки прошлой записи.
    std::map<ResourceId, std::unique_ptr<TerrainFileWriter>> m_writers;
};

// Карты ландшафта под новые настройки settings: высоты - по прямой между
// отсчётами в новых сетке и диапазоне, дыры - ближайший отсчёт, веса -
// ближайший тексель; новый слой пуст (первый слой у ландшафта без слоёв -
// полный), убранный слой отдаёт вес остальным. Размер в метрах карты не
// меняет. false и причина в error, если настройки не годятся.
bool resizeTerrain(TerrainData& data, const TerrainSettings& settings, std::string& error);

// Новый узел "Terrain" с Terrain и TerrainCollider и новым файлом
// Terrain.yterrain в папке сцены (по умолчанию - корень проекта): ровная
// земля на высоте 0, середина там, куда смотрит окно сцены (dropPoint).
// Одна правка; узел выбирается. nullptr - файл не создался.
Node3D* createTerrain(EditorSession& session, const SnapSettings& snap);

} // namespace yqlora::editor
