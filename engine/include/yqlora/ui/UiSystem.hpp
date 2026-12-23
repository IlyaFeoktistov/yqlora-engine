#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace yqlora {

class UiCanvas;

// Размер экрана, пока владелец сцены его не задал.
inline constexpr Vec2 kDefaultScreenSize{1920.0f, 1080.0f};

// Раскладка интерфейса игрока: холсты сцены и прямоугольники их элементов.
// Раскладывает в lateUpdate, после того как скрипты поменяли значения, и
// ещё раз перед кадром (updateTransforms), если с тех пор что-то
// изменилось: в редакторе, без шагов кадра, тоже. Сначала минимальные
// размеры от листьев вверх, затем прямоугольники от холста вниз.
class YQLORA_API UiSystem final : public SceneSystem {
public:
    YQLORA_TYPE(UiSystem, SceneSystem)

    using SceneSystem::SceneSystem;

    void lateUpdate(float deltaSeconds) override;
    void updateTransforms() override;
    void onBranchChanged(Node& node) override;

    // Размер в пикселях области, куда рисуется игра: окна игры или окна
    // "Игра" редактора. Задаёт владелец сцены.
    const Vec2& screenSize() const
    {
        return m_screenSize;
    }

    void setScreenSize(const Vec2& size);

    // Раскладывает, если раскладка устарела; иначе ничего не делает. Если
    // раскладка сама её устарила (надпись с переносом получила другую
    // ширину и стала другой высоты), раскладывает ещё раз, но не больше
    // kMaxLayoutPasses раз за вызов.
    void layout();

    static constexpr int kMaxLayoutPasses = 4;

    void invalidate()
    {
        m_dirty = true;
    }

    bool dirty() const
    {
        return m_dirty;
    }

    // Холсты сцены по возрастанию order, при равном - в порядке входа в сцену.
    std::span<UiCanvas* const> canvases() const
    {
        return m_canvases;
    }

private:
    friend class UiCanvas;

    void add(UiCanvas& canvas);
    void remove(const UiCanvas& canvas);
    void sortCanvases();
    void layoutCanvas(UiCanvas& canvas);

    // Язык сменился: переведённые надписи другой длины.
    void checkTranslations();

    std::vector<UiCanvas*> m_canvases;
    Vec2 m_screenSize = kDefaultScreenSize;
    bool m_dirty = true;
    std::uint64_t m_translationRevision = 0;
};

} // namespace yqlora
