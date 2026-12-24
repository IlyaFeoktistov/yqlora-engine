#pragma once

#include "yqlora/reflection/Property.hpp"

#include <vector>

namespace yqlora {
class Node;
class ParticleEmitter;
class Scene;
} // namespace yqlora

namespace yqlora::editor {

inline constexpr float kMinPreviewSpeed = 0.0f;
inline constexpr float kMaxPreviewSpeed = 4.0f;

// Частицы выбранного узла в окне сцены, без Play: эмиттеры узла и его
// потомков играют своим шагом, пока узел выбран. Это состояние частиц,
// а не правка сцены: в историю и в файл ничего не идёт. Эффект, который
// кончился, начинается снова, чтобы его было видно. Выбор сменился или
// начался Play - частицы прежних эмиттеров убираются.
class ParticlePreview {
public:
    // Кадр редактора: selected - выбранный узел (nullptr - ничего).
    void update(Scene& scene, const Node* selected, bool playing, float deltaSeconds);

    // Эффекты с начала, живые частицы убираются.
    void restart(Scene& scene);

    bool paused() const
    {
        return m_paused;
    }

    void setPaused(bool paused)
    {
        m_paused = paused;
    }

    // Множитель времени предпросмотра, kMinPreviewSpeed..kMaxPreviewSpeed.
    float speed() const
    {
        return m_speed;
    }

    void setSpeed(float speed);

    // Есть эмиттеры для предпросмотра.
    bool active() const
    {
        return !m_emitters.empty();
    }

    std::vector<ParticleEmitter*> emitters(const Scene& scene) const;

    int particleCount(const Scene& scene) const;

private:
    // Убирает частицы эмиттеров предпросмотра и забывает их.
    void stop(const Scene& scene);

    std::vector<ComponentRef<ParticleEmitter>> m_emitters;
    const Node* m_selected = nullptr;
    bool m_paused = false;
    float m_speed = 1.0f;
};

} // namespace yqlora::editor
