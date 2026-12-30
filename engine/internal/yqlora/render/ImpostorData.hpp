#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/resource/CookedFormat.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>

namespace yqlora {

// Расширение и начало файла импостера.
inline constexpr std::string_view kImpostorFileExtension = ".yimpostor";
inline constexpr std::string_view kImpostorFileMagic = "YQIMPOST";

// Поле ImpostorData со ссылкой на материал (NestedLink).
inline constexpr std::string_view kImpostorMaterialField = "material";

// Ключи вложенных ресурсов файла импостеров для меша модели с ключом
// meshKey ("mesh:Trunk"): импостер, его материал и атлас (suffix - имя
// атласа, "color" и другие).
YQLORA_API std::string impostorKey(std::string_view meshKey);
YQLORA_API std::string impostorMaterialKey(std::string_view meshKey);
YQLORA_API std::string impostorAtlasKey(std::string_view meshKey, std::string_view suffix);

// Как снимать импостер: кадров по стороне атласа, сторона кадра в
// пикселях, только верхняя полусфера (то, что стоит на земле) или вся
// сфера (видно и снизу).
struct ImpostorSettings {
    int frames = 12;
    int frameSize = 96;
    bool hemisphere = true;
    // Доля высоты экрана, ниже которой меш рисуется импостером (как порог
    // уровня детализации, MeshLod::screenSize).
    float screenSize = 0.08f;

    bool operator==(const ImpostorSettings&) const = default;
};

// Пределы настроек: меньше двух кадров смешивать нечего, кадр меньше 16
// пикселей ничего не различает, а больше 512 - мегабайты на одно дерево.
inline constexpr int kMinImpostorFrames = 2;
inline constexpr int kMaxImpostorFrames = 32;
inline constexpr int kMinImpostorFrameSize = 16;
inline constexpr int kMaxImpostorFrameSize = 512;

// Импостер меша: картинка меша, снятая с frames x frames направлений
// октаэдра, вместо его треугольников вдали. Направления - узлы сетки
// кадров (impostorDirection): кадр (0, 0) и (frames - 1, frames - 1) лежат
// на краях октаэдра, поэтому горизонт (а у сферы - и низ) снят точно.
// Кадр - ортографический вид сферы center, radius в осях меша, с базисом
// impostorFrameBasis. Атласы - вложенные текстуры файла: кадр (x, y)
// занимает пиксели [x * frameSize, (x + 1) * frameSize) по ширине и так же
// строки по высоте. Строки - в координатах текстуры: строка 0 - v = 0,
// и верх картинки кадра (ось "вверх" базиса) - в сторону больших v.
struct ImpostorData {
    static constexpr std::string_view kResourceKind = kinds::kImpostor;

    // Кадров по стороне атласа.
    int frames = 0;
    // Сторона кадра в пикселях.
    int frameSize = 0;
    // Только верхняя полусфера: то, что стоит на земле и снизу не видно.
    bool hemisphere = true;
    Vec3 center{0.0f};
    float radius = 0.0f;
    // Доля экрана, ниже которой рисуется импостер (ImpostorSettings).
    float screenSize = 0.0f;
    // Материал импостера (встроенный шейдер Impostor над атласами).
    ResourceId material = 0;
};

// Файл импостеров модели (oak.glb.yimpostor рядом с oak.glb): импостеры её
// мешей вложенными ресурсами. meshes - импостер по ключу меша в модели
// ("mesh:Trunk"), ссылками на вложенные (поле ссылки - ключ меша).
struct ImpostorSetData {
    static constexpr std::string_view kResourceKind = kinds::kImpostorSet;

    std::map<std::string, ResourceId, std::less<>> meshes{};
    // Ключ того, из чего запечено (меши, материалы, текстуры, настройки):
    // редактор по нему видит, что импостеры устарели.
    std::uint64_t source = 0;
};

// Направление на зрителя (единичное, в осях меша) для точки uv 0..1
// квадрата октаэдра; с hemisphere квадрат - только верхняя полусфера.
YQLORA_API Vec3 impostorDirection(const Vec2& uv, bool hemisphere);

// Обратное к impostorDirection; у полусферы направление вниз прижимается к
// горизонту.
YQLORA_API Vec2 impostorUv(const Vec3& direction, bool hemisphere);

// Направление кадра (x, y) сетки frames x frames.
YQLORA_API Vec3 impostorFrameDirection(int x, int y, int frames, bool hemisphere);

// Оси кадра с направлением на зрителя direction: столбцы - вправо по
// картинке, вверх по картинке, на зрителя. Вверх - по +Y меша, а у взгляда
// почти вдоль Y - по -Z.
YQLORA_API Mat3 impostorFrameBasis(const Vec3& direction);

// Вид и проекция кадра с направления direction: ортографическая камера
// снаружи сферы center, radius, вся сфера в кадре.
// Точка камеры кадра.
YQLORA_API Vec3 impostorFrameEye(const Vec3& center, float radius, const Vec3& direction);
YQLORA_API Mat4 impostorFrameView(const Vec3& center, float radius, const Vec3& direction);
YQLORA_API Mat4 impostorFrameProjection(float radius);

// Двоичные формы ImpostorData и ImpostorSetData (кэш импорта, пакет, тело
// файла .yimpostor).
YQLORA_API CookedFormat impostorCookedFormat();
YQLORA_API CookedFormat impostorSetCookedFormat();

// Читает файл .yimpostor: набор импостеров модели, их материалы и атласы
// вложенными ресурсами (см. impostorFileBytes в библиотеке импорта).
class YQLORA_API ImpostorLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    std::span<const std::string_view> nestedKinds() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
