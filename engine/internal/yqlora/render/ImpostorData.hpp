#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/resource/CookedFormat.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <span>
#include <string_view>

namespace yqlora {

// Расширение и начало файла импостера.
inline constexpr std::string_view kImpostorFileExtension = ".yimpostor";
inline constexpr std::string_view kImpostorFileMagic = "YQIMPOST";

// Ключи вложенных ресурсов файла импостера: материал и атласы.
inline constexpr std::string_view kImpostorMaterialKey = "material:impostor";
inline constexpr std::string_view kImpostorColorKey = "texture:color";
inline constexpr std::string_view kImpostorNormalDepthKey = "texture:normalDepth";
inline constexpr std::string_view kImpostorSurfaceKey = "texture:surface";
inline constexpr std::string_view kImpostorEmissionKey = "texture:emission";

// Поле ImpostorData со ссылкой на материал (NestedLink).
inline constexpr std::string_view kImpostorMaterialField = "material";

// Как снимать импостер: кадров по стороне атласа, сторона кадра в
// пикселях, только верхняя полусфера (то, что стоит на земле) или вся
// сфера (видно и снизу).
struct ImpostorSettings {
    int frames = 12;
    int frameSize = 96;
    bool hemisphere = true;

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
    // Материал импостера (встроенный шейдер Impostor над атласами).
    ResourceId material = 0;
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

// Двоичная форма ImpostorData (кэш импорта, пакет) и тело файла .yimpostor.
YQLORA_API CookedFormat impostorCookedFormat();

// Читает файл .yimpostor: импостер, его материал и атласы вложенными
// ресурсами (см. impostorFileBytes в библиотеке импорта).
class YQLORA_API ImpostorLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    std::span<const std::string_view> nestedKinds() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
