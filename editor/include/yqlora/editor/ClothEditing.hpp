#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/math/Ray.hpp"
#include "yqlora/reflection/EnumNames.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace yqlora {
class Cloth;
class Node;
class ResourceCache;
class Scene;
class SoftBody;
} // namespace yqlora

namespace yqlora::editor {

class ComponentSnapshot;
class EditorSession;

// Заготовки ткани: задают материал, воздух и итерации под вид ткани;
// дальше это обычные значения.
enum class ClothPreset : std::uint8_t {
    Flag,
    Curtain,
    Cape,
    Sail,
    Net,
};

// Ставит значения заготовки и больше ничего: закрепление, меши и бюджет
// остаются.
void applyClothPreset(Cloth& cloth, ClothPreset preset);

inline constexpr float kMinClothBrushSize = 0.01f;
inline constexpr float kMaxClothBrushSize = 20.0f;

// Кисть закрепления: шар size метров вокруг точки ткани под курсором.
// Мазок тянет вес закрепления частиц в шаре к value (0 - закреплена, 1 -
// свободна) на спад кисти: в середине - до value, к краю - всё меньше.
struct ClothPinBrush {
    float size = 0.3f;
    float value = 0.0f;
};

// Спад кисти на расстоянии distance от середины шара size: 1 в середине,
// плавно до 0 на краю.
float clothBrushFalloff(float distance, float size);

// Веса закрепления после мазка в point (в мире) по частицам particles (в
// мире): список weights дополняется свободными до числа частиц.
std::vector<float> paintPinWeights(
    std::span<const float> weights,
    std::span<const Vec3> particles,
    const Vec3& point,
    const ClothPinBrush& brush
);

// Частицы ткани в покое в мире (слитые вершины меша симуляции или
// отрисовки) и треугольники по ним. Пусто - меша нет или ткань вне сцены.
struct ClothParticles {
    std::vector<Vec3> positions;
    std::vector<std::array<std::uint32_t, 3>> triangles;
};

ClothParticles clothParticles(const Cloth& cloth, ResourceCache& resources);

// Ближайшая точка попадания луча в треугольники particles.
std::optional<Vec3> clothHit(const ClothParticles& particles, const Ray& ray);

// Ткань в редакторе: кисть закрепления по частицам выбранной ткани (один
// штрих - один шаг истории), заготовки одним шагом истории и просмотр
// мягких тел выбранного узла в редактируемой сцене, без Play и без правки
// сцены.
class ClothEditing {
public:
    explicit ClothEditing(EditorSession& session);
    ~ClothEditing();

    ClothEditing(const ClothEditing&) = delete;
    ClothEditing& operator=(const ClothEditing&) = delete;

    // Кисть включена: окно сцены рисует ей вместо выбора щелчком.
    bool painting = false;
    ClothPinBrush brush;

    // Ткань выбранного узла; nullptr - нет или идёт игра.
    Cloth* target() const;
    // Частицы target в покое: для кисти, их цветов и гизмо.
    const ClothParticles& particles();

    bool beginStroke(const Ray& ray);
    void continueStroke(const Ray& ray);
    // Штрих в историю; false - штриха не было или он ничего не поменял.
    bool endStroke();
    bool stroking() const
    {
        return m_stroke != nullptr;
    }

    // Заготовка для target одним шагом истории.
    bool applyPreset(ClothPreset preset);

    // Просмотр мягких тел выбранного узла: идут в редактируемой сцене,
    // пока узел выбран и игра не идёт.
    void setPreviewing(bool previewing);
    bool previewing() const
    {
        return m_previewing;
    }

    // Тела снова в позе покоя, просмотр продолжается.
    void resetPreview();
    // Кадр редактора: шаги просмотра; смена выбора или Play его гасят.
    void update(float deltaSeconds);

private:
    std::vector<SoftBody*> previewBodies() const;
    void stopPreview();
    void paintAt(const Ray& ray);

    EditorSession& m_session;
    std::unique_ptr<ComponentSnapshot> m_stroke;
    bool m_previewing = false;
    const Node* m_previewNode = nullptr;
    ClothParticles m_particles;
};

} // namespace yqlora::editor

YQLORA_ENUM_NAMES(yqlora::editor::ClothPreset, "Flag", "Curtain", "Cape", "Sail", "Net")
