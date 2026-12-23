#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora {

class EngineServices;
class InputFeeder;
class InputSettings;

// Запущенная игра: её сцена и её доля кадра (см. frame.md). Позже здесь же
// смена сцен по запросу скрипта.
class YQLORA_API GameRuntime {
public:
    explicit GameRuntime(const EngineServices& services);

    Scene& scene()
    {
        return m_scene;
    }

    // Размер окна игры в пикселях: по нему раскладывается интерфейс игрока.
    void setScreenSize(const Vec2& size);
    // Ввод интерфейса игрока до шагов кадра (UiInputSystem::handleInput);
    // pointer - курсор в пикселях окна.
    void handleUiInput(InputFeeder& input, const InputSettings& settings, const Vec2& pointer);
    // Поле ввода в фокусе: окну нужен ввод текста.
    bool wantsTextInput() const;
    void simulate(float deltaSeconds);
    void updateTransforms();
    // Кадр игры и её отладка: каналы, которые она включила сама (DebugDraw).
    FrameData extract(float aspect);

private:
    Scene m_scene;
};

} // namespace yqlora
