#pragma once

#include "yqlora/foliage/FoliageData.hpp"
#include "yqlora/math/Ray.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/scene/ObjectId.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <span>
#include <utility>
#include <vector>

namespace yqlora {
class Foliage;
class Node3D;
} // namespace yqlora

namespace yqlora::editor {

class EditorSession;
struct SnapSettings;
struct SurfaceHit;

// Инструмент панели "Растительность".
enum class FoliageTool : std::uint8_t {
    Paint,
    Erase,
};

inline constexpr float kMinFoliageBrushRadius = 0.25f;
inline constexpr float kMaxFoliageBrushRadius = 200.0f;
// Плотность кисти - экземпляров на столько квадратных метров.
inline constexpr float kFoliageDensityArea = 100.0f;
inline constexpr float kMaxFoliageDensity = 1000.0f;

// Кисть экземпляров: круг radius метров по поверхности под курсором (любой:
// меш или ландшафт). Рисование доводит число экземпляров вида kind в круге
// до density на kFoliageDensityArea кв. м, не ближе spacing метров друг к
// другу; стирание убирает экземпляры вида kind (allKinds - любого) в круге.
// Новый экземпляр: масштаб - случайный между minScale и maxScale, поворот -
// случайный вокруг вертикали (randomYaw), а с alignToNormal - вокруг
// нормали поверхности. Экземпляр не встаёт там, где склон поверхности вне
// minSlope..maxSlope градусов (bySlope) или высота мира вне
// minHeight..maxHeight метров (byHeight).
struct FoliageBrush {
    float radius = 8.0f;
    float density = 4.0f;
    float spacing = 2.0f;
    std::uint32_t kind = 0;
    bool allKinds = false;
    float minScale = 0.8f;
    float maxScale = 1.2f;
    bool randomYaw = true;
    bool alignToNormal = false;
    bool bySlope = false;
    float minSlope = 0.0f;
    float maxSlope = 30.0f;
    bool byHeight = false;
    float minHeight = 0.0f;
    float maxHeight = 100.0f;
};

// Две оси круга кисти в плоскости поверхности с единичной нормалью normal.
std::pair<Vec3, Vec3> foliageBrushAxes(const Vec3& normal);

// Разница экземпляров одного файла до и после штриха: убранные (номер до
// штриха и экземпляр, по возрастанию номеров) и добавленные в конец.
struct FoliageChange {
    ResourceId resource = 0;
    std::vector<std::pair<std::size_t, FoliageInstance>> removed{};
    std::vector<FoliageInstance> added{};
};

// Разница after против before, если after - это before без части
// экземпляров и с новыми в конце (так меняет штрих).
FoliageChange foliageChange(
    ResourceId resource,
    const std::vector<FoliageInstance>& before,
    const std::vector<FoliageInstance>& after
);

// Применяет change к instances (forward) или откатывает его.
void applyFoliageChange(std::vector<FoliageInstance>& instances, const FoliageChange& change, bool forward);

// Новые виды kinds для data: вид, равный прежнему, иначе вид на том же
// месте списка, если его ещё не взяли, забирает его экземпляры (номер вида
// у них меняется); экземпляры видов, которых больше нет, убираются.
void remapFoliageKinds(FoliageData& data, std::vector<FoliageKind> kinds);

// Кисть панели "Растительность" по Foliage выбранного узла, чей ресурс -
// свой файл проекта. Штрих правит копию экземпляров у компонента (картинка
// и столкновения сразу видят её), конец штриха - одна правка в истории:
// данные уходят в кэш ресурсов и в файл .yfoliage, а копии компонентов с
// этим файлом забываются. Во время игры кисти нет.
class FoliageEditing {
public:
    explicit FoliageEditing(EditorSession& session);

    FoliageEditing(const FoliageEditing&) = delete;
    FoliageEditing& operator=(const FoliageEditing&) = delete;

    // Кисть включена: окно сцены рисует ей вместо выбора щелчком.
    bool active = false;
    // Кадр интерфейса, в котором окно кисти последний раз было видно. Кисть
    // выбрана (active), но работает, только пока окно видно: ушли на другую
    // вкладку - окно сцены снова выбирает щелчком, вернулись - та же кисть.
    int panelFrame = -1;
    FoliageTool tool = FoliageTool::Paint;
    FoliageBrush brush;

    // nullptr - править нечего (или идёт игра).
    Foliage* target() const;
    // Виды target (пусто без него).
    std::span<const FoliageKind> kinds() const;

    // Поверхность под лучом мира (меш или ландшафт).
    std::optional<SurfaceHit> surfaceUnder(const Ray& ray) const;

    // Штрих по target с первым мазком в hit. false - править нечего.
    bool beginStroke(const SurfaceHit& hit);
    // Мазок в hit.
    void continueStroke(const SurfaceHit& hit);
    // Штрих в историю; false - штриха не было или он ничего не поменял.
    bool endStroke();
    bool stroking() const
    {
        return m_stroke.has_value();
    }

    // Разница - в кэш и в файл (отмена и повтор штриха). false - ресурс не
    // загружен или файл не записался.
    bool applyChange(const FoliageChange& change, bool forward);

    // Новые виды ресурса id (инспектор, панель): экземпляры следуют за
    // видами (remapFoliageKinds), модели префабов, которых раньше не было,
    // получают импостеры (enableImpostors). Как правки ресурсов в инспекторе -
    // без истории. false - ресурс не правится.
    bool changeKinds(ResourceId id, std::vector<FoliageKind> kinds);

    // Включает настройку импорта "Импостер" моделям, из которых префаб
    // prefab берёт меши, если её у них нет: дальние экземпляры рисуются
    // импостером, а не мешем.
    void enableImpostors(ResourceId prefab);

private:
    struct Stroke {
        NodeId node = 0;
        ResourceId resource = 0;
        std::vector<FoliageInstance> before{};
    };

    Foliage* strokeTarget() const;
    void paint(Foliage& foliage, const SurfaceHit& hit);
    // Пускают ли пределы кисти экземпляр в точку попадания.
    bool allowed(const SurfaceHit& hit) const;

    EditorSession& m_session;
    std::optional<Stroke> m_stroke;
    std::minstd_rand m_random;
};

// Новый узел "Foliage" с Foliage и новым пустым файлом Foliage.yfoliage в
// папке сцены (по умолчанию - корень проекта) в начале мира: экземпляры
// ставит кисть, поэтому оси узла - оси мира. Одна правка; узел выбирается.
// nullptr - файл не создался.
Node3D* createFoliage(EditorSession& session);

} // namespace yqlora::editor

YQLORA_ENUM_NAMES(yqlora::editor::FoliageTool, "Paint", "Erase");
