#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/debug/DebugChannels.hpp"
#include "yqlora/debug/DebugRequest.hpp"
#include "yqlora/reflection/TypeName.hpp"

#include <string_view>

namespace yqlora {

class DebugLines;
class Node;
class Scene;

// Подсистема сцены: физика, звук, рендер, трансформы. Главная точка
// расширения: модуль регистрирует систему и её компоненты, а Scene, цикл
// кадра и приложение не меняются.
//
//   registry.registerSystem<PhysicsWorld>();     // конструктор PhysicsWorld(Scene&)
//   scene.system<PhysicsWorld>()                 // компонент регистрирует тело в onEnterScene
//
// Каждая сцена создаёт по экземпляру каждой зарегистрированной системы, в
// порядке регистрации. Сцена редактора тоже, но шаги кадра (advance) делает
// только копия Play.
class YQLORA_API SceneSystem {
public:
    explicit SceneSystem(Scene& scene)
        : m_scene(scene)
    {
    }

    virtual ~SceneSystem();

    SceneSystem(const SceneSystem&) = delete;
    SceneSystem& operator=(const SceneSystem&) = delete;

    // Корень иерархии систем, как Node у узлов: typeName чисто виртуальный,
    // поэтому без YQLORA_TYPE. Базы в реестре нет.
    using YqloraThisType = SceneSystem;
    using YqloraBaseType = void;

    static constexpr std::string_view staticTypeName()
    {
        return "SceneSystem";
    }

    virtual std::string_view typeName() const = 0;

    Scene& scene() const
    {
        return m_scene;
    }

    // Шаги кадра, порядок - в Scene::advance. fixedUpdate - перед
    // onFixedUpdate компонентов, afterFixedUpdate - после него (шаг физики:
    // силы, добавленные скриптами в onFixedUpdate, действуют в том же шаге),
    // update - после onUpdate, lateUpdate - после onLateUpdate (список
    // отрисовки, звук).
    virtual void fixedUpdate(float /*stepSeconds*/)
    {
    }

    virtual void afterFixedUpdate(float /*stepSeconds*/)
    {
    }

    virtual void update(float /*deltaSeconds*/)
    {
    }

    virtual void lateUpdate(float /*deltaSeconds*/)
    {
    }

    // Конец кадра, после отложенных изменений дерева и уже вне кадра: здесь
    // система может менять дерево сразу (смена уровня, SceneRequests).
    // Компоненты, вошедшие в сцену здесь, участвуют со следующего кадра.
    virtual void endFrame()
    {
    }

    // Ветка node изменилась так, что меняется, кто из её узлов и компонентов
    // участвует в подсистемах: перенос к другому родителю, узел включили
    // или выключили, сменили слой, компонент узла включили или выключили.
    // Зовётся и в редакторе, вне кадра и внутри него; узлы ещё в сцене.
    virtual void onBranchChanged(Node& /*node*/)
    {
    }

    // После симуляции и отложенных изменений дерева, перед Extract: мировые
    // матрицы изменённых узлов. Вызывается и в редакторе, без advance.
    virtual void updateTransforms()
    {
    }

    // Отладочная отрисовка системы (формы коллайдеров, контакты): её линии
    // каналов из request.channels. Зовётся при сборке кадра, после updateTransforms,
    // и в редакторе тоже, только если какой-то канал показан.
    virtual void drawDebug(DebugLines& /*lines*/, const DebugRequest& /*request*/)
    {
    }

    // Каналы, которые система рисует: из них выбирают, что показывать.
    virtual void addDebugChannels(DebugChannels& /*channels*/) const
    {
    }

    // Модуль типов module сейчас выгрузят (Scene::beforeModuleUnload):
    // объекты его типов, которые держит система, отпускаются здесь.
    virtual void beforeModuleUnload(std::string_view /*module*/)
    {
    }

private:
    Scene& m_scene;
};

} // namespace yqlora
