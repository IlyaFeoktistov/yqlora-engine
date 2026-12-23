#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/math/Rect.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace yqlora {

// Вершина интерфейса: положение в пикселях экрана от левого верхнего угла,
// координаты текстуры и цвет в sRGB с прямой (не умноженной) альфой. У
// прямоугольника со скруглением (addBox) текстуры нет, и uv - точка от его
// середины; box - половина размера, радиус углов и толщина рамки (нули -
// не прямоугольник со скруглением), borderColor - цвет рамки.
struct UiVertex {
    Vec2 position{0.0f};
    Vec2 uv{0.0f};
    Vec4 color{1.0f};
    Vec4 box{0.0f};
    Vec4 borderColor{0.0f};
};

// Скругление и рамка прямоугольника addBox, в единицах элемента.
struct UiBox {
    float cornerRadius = 0.0f;
    float borderWidth = 0.0f;
    Vec4 borderColor{0.0f};
};

// Подряд идущие треугольники с одной текстурой и одной обрезкой: один
// вызов рисования.
struct UiDrawBatch {
    // 0 - без текстуры (белая).
    ResourceId texture = 0;
    // Прямоугольник обрезки в пикселях экрана; nullopt - без обрезки.
    std::optional<Rect> clip;
    // Глифы из атласа полей расстояний: их координаты текстуры - в
    // пикселях атласа (он растёт, и доли бы сместились), а рисуются они
    // по полю, а не цветом текстуры.
    bool distanceField = false;
    std::uint32_t firstVertex = 0;
    std::uint32_t vertexCount = 0;
};

// Что рисует интерфейс игрока за кадр: треугольники по три вершины,
// собранные в пакеты по текстуре и обрезке в порядке рисования. Элементы
// добавляют в него себя в своих единицах холста, а список переводит их в
// пиксели экрана текущим преобразованием (масштаб холста, поворот и
// масштаб элементов).
class YQLORA_API UiDrawList {
public:
    // Из единиц элемента в пиксели экрана; ставит проход рисования перед
    // каждым элементом.
    const Mat3& transform() const
    {
        return m_transform;
    }

    void setTransform(const Mat3& transform)
    {
        m_transform = transform;
    }

    // Дальше рисуется только внутри rect (пиксели экрана), пересечённого с
    // нынешней обрезкой; popClip возвращает прежнюю.
    void pushClip(const Rect& rect);
    void popClip();

    std::optional<Rect> clip() const
    {
        return m_clips.empty() ? std::nullopt : std::optional<Rect>(m_clips.back());
    }

    // Прямоугольник rect с куском текстуры uv (доли от левого верхнего угла).
    void addRect(
        const Rect& rect,
        const Vec4& color,
        ResourceId texture = 0,
        const Rect& uv = Rect{Vec2(0.0f), Vec2(1.0f)}
    );

    // Прямоугольник цвета color со скруглёнными углами и рамкой: край
    // считается по полю расстояний и сглажен на пиксель экрана при любом
    // масштабе и повороте. Радиус не больше половины меньшей стороны.
    void addBox(const Rect& rect, const Vec4& color, const UiBox& box);

    // Прямоугольник из картинки size пикселей с границами разреза borders
    // (левая, верхняя, правая, нижняя, в пикселях картинки): углы
    // размером как в картинке, умноженные на borderScale, края и середина
    // тянутся. Если rect меньше суммы углов, углы сжимаются пропорционально.
    void addNineSlice(
        const Rect& rect,
        const Vec4& color,
        ResourceId texture,
        const Vec2& size,
        const Vec4& borders,
        float borderScale = 1.0f
    );

    // Глиф из атласа полей расстояний texture: rect в единицах элемента,
    // pixels - его прямоугольник в пикселях атласа.
    void addGlyph(const Rect& rect, const Rect& pixels, const Vec4& color, ResourceId texture);

    std::span<const UiVertex> vertices() const
    {
        return m_vertices;
    }

    std::span<const UiDrawBatch> batches() const
    {
        return m_batches;
    }

    void clear();

private:
    // Треугольники куска: положения в единицах элемента и координаты текстуры.
    void addQuad(const Rect& rect, const Rect& uv, const Vec4& color, ResourceId texture, bool distanceField = false);
    UiDrawBatch& batchFor(ResourceId texture, bool distanceField);

    Mat3 m_transform{1.0f};
    std::vector<Rect> m_clips;
    std::vector<UiVertex> m_vertices;
    std::vector<UiDrawBatch> m_batches;
};

// Ограничивающий прямоугольник rect после transform (единицы элемента ->
// пиксели экрана).
YQLORA_API Rect transformedBounds(const Mat3& transform, const Rect& rect);

} // namespace yqlora
