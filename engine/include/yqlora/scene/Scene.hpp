#pragma once

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/ComponentIndex.hpp"
#include "yqlora/scene/ComponentLifecycle.hpp"
#include "yqlora/scene/GameTime.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/NodeIndex.hpp"
#include "yqlora/scene/Prefab.hpp"
#include "yqlora/scene/SceneSystems.hpp"
#include "yqlora/scene/TreeChangeQueue.hpp"

#include <concepts>
#include <memory>
#include <ranges>
#include <span>
#include <string>
#include <string_view>

namespace yqlora {

class DebugLines;

// Дерево узлов с одним корнем. Новая сцена пуста:
// корня нет, пока его не создадут (любого типа: Node, Node3D, ...).
class YQLORA_API Scene {
public:
    // Службы задаёт владелец сцены и они переживают её; см. EngineServices::none().
    // Системы сцены создаются здесь, по одной на каждый тип в реестре.
    explicit Scene(const EngineServices& services);
    ~Scene();

    // Узлы сцены хранят указатель на неё, поэтому сцену не копируют и не перемещают.
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    const EngineServices& services() const
    {
        return m_services;
    }

    bool empty() const
    {
        return !m_root;
    }

    // nullptr, если сцена пуста.
    Node* root()
    {
        return m_root.get();
    }

    const Node* root() const
    {
        return m_root.get();
    }

    // Создаёт корень типа T. Прежний корень со всем деревом уничтожается.
    template <std::derived_from<Node> T, typename... Args>
    T& createRoot(Args&&... args)
    {
        auto node = std::make_unique<T>(std::forward<Args>(args)...);
        T& ref = *node;
        setRoot(std::move(node));

        return ref;
    }

    // Делает узел корнем (у него не должно быть родителя). Прежний корень
    // уничтожается; nullptr очищает сцену.
    void setRoot(std::unique_ptr<Node> root);

    // Забирает дерево из сцены, сцена становится пустой. Запущенное в игре останавливается.
    std::unique_ptr<Node> takeRoot();

    // Уничтожает узел этой сцены со всей веткой, корень тоже. Во время кадра
    // (см. inFrame) - в его конце, чтобы ни одна фаза не видела наполовину
    // изменённое дерево; вне кадра - сразу.
    void destroy(Node& node);

    // Снимает компонент узла этой сцены и уничтожает его: onDisable и onStop,
    // если он участвовал в игре. Во время кадра - в его конце, как узел.
    // Встроенный компонент и тот, без которого останутся другие (requires),
    // не снимаются: false и сообщение в лог.
    bool destroy(Component& component);

    // Переносит узел последним ребёнком parent той же сцены, компоненты не
    // останавливаются. Что станет с положением, решает keepWorld: умолчания
    // нет, любое кого-то удивило бы. Когда применяется - как у
    // destroy. Корень и перенос внутрь своей же ветки - ошибка программы.
    void setParent(Node& node, Node& parent, KeepWorld keepWorld);

    // Новый экземпляр префаба или модели последним ребёнком parent этой сцены
    // (новый ID экземпляра, без переопределений); возвращает его корень. Во
    // время кадра узлы участвуют со следующего, как другие созданные в нём.
    // nullptr с причиной в логе, если prefab не развернулся (не префаб,
    // сцена, нет файла). Для объектов, которые появляются часто (пули), -
    // PrefabPool: он не разворачивает префаб на ходу.
    Node* instantiate(const Ref<Prefab>& prefab, Node& parent);

    // Идёт кадр (advance): изменения дерева ждут его конца, а компоненты,
    // включённые в нём (и узлы, созданные в нём), участвуют со следующего.
    bool inFrame() const
    {
        return m_lifecycle.inFrame();
    }

    // Сцена идёт как игра: копия Play в редакторе и сцена собранной игры.
    // Редактируемая сцена - нет; в ней не работают постоянные подписчики
    // событий (то, что связано в инспекторе), чтобы правка не запускала игру.
    bool playing() const
    {
        return m_playing;
    }

    void setPlaying(bool playing)
    {
        m_playing = playing;
    }

    // Компоненты в дереве сцены ровно этого типа (без наследников), в порядке
    // попадания в сцену. Так подсистемы находят свои компоненты без обхода дерева.
    template <std::derived_from<Component> T>
    auto components() const
    {
        return componentsOfType(typeNameOf<T>()) | std::views::transform([](Component* component) {
                   return static_cast<T*>(component);
               });
    }

    // Узел сцены по ID или ссылке; nullptr, если его в сцене нет.
    Node* find(NodeId id) const
    {
        return m_nodes.find(id);
    }

    Node* find(const NodeRef& ref) const;

    // Узел по ссылке, если он типа T или наследник: scene.find<Light3D>(lamp).
    template <std::derived_from<Node> T>
    T* find(const NodeRef& ref) const
    {
        return dynamic_cast<T*>(find(ref));
    }

    // Компонент по ссылке; nullptr, если узла или компонента в сцене нет или
    // он не того типа.
    Component* find(const ComponentRef<>& ref) const;

    template <std::derived_from<Component> T>
        requires(!std::same_as<T, Component>)
    T* find(const ComponentRef<T>& ref) const
    {
        return dynamic_cast<T*>(find(ComponentRef<>{ref.node, ref.component}));
    }

    // Узлы группы (Node::groups) в порядке, в каком они в неё вошли.
    std::span<Node* const> group(std::string_view name) const
    {
        return m_nodes.group(name);
    }

    // По имени типа: так находятся и типы, описанные во время выполнения, у
    // которых нет своего C++-класса (все скрипты Luau - один LuauScript).
    std::span<Component* const> componentsOfType(std::string_view typeName) const;

    // Узлов и компонентов в сцене (статистика кадра).
    std::size_t nodeCount() const
    {
        return m_nodes.size();
    }

    std::size_t componentCount() const
    {
        return m_components.size();
    }

    // Модуль типов module сейчас выгрузят: системы отпускают объекты его
    // типов, которые держат сами (узлы деревьев поведения), пока код ещё
    // загружен. Компоненты модуля снимает тот, кто выгружает.
    void beforeModuleUnload(std::string_view module);

    // Система сцены типа T; nullptr, если такая не зарегистрирована.
    template <std::derived_from<SceneSystem> T>
    T* system() const
    {
        return m_systems.get<T>();
    }

    // Мировые матрицы изменённых узлов, см. SceneSystem::updateTransforms.
    // Цикл кадра вызывает после advance, редактор - перед отрисовкой.
    void updateTransforms();

    // Отладочные линии систем по каналам channels (SceneSystem::drawDebug);
    // без каналов - ничего. Перед этим - updateTransforms.
    void drawDebug(DebugLines& lines, const DebugChannels& channels);

    // Каналы, которые рисуют системы сцены.
    DebugChannels debugChannels() const;

    GameTime& time()
    {
        return m_time;
    }

    const GameTime& time() const
    {
        return m_time;
    }

    // Кадр игры длиной realDelta секунд по часам. Весь порядок кадра - здесь:
    // onEnable и onStart новым компонентам, фиксированные шаги, update,
    // lateUpdate (системы - рядом с компонентами, см. SceneSystem), затем
    // отложенные изменения дерева. Вызывают только участвующие компоненты (activeAndEnabled),
    // у типа которых эта фаза переопределена. Исключение из вызова жизненного
    // цикла выключает компонент и уходит в лог, кадр идёт дальше.
    void advance(float realDelta);

    // Игра остановлена: onDisable и onStop у всего, что успело запуститься.
    void stop();

private:
    friend class Node;
    friend class Component;
    // Компонент вошёл в дерево сцены или вышел из него: индекс по типам
    // и, если он участвует в игре, списки фаз.
    void enterComponent(Component& component);
    void exitComponent(Component& component);

    // Узел вошёл в дерево сцены, вышел из него или сменил ID или группы:
    // индекс узлов.
    void enterNode(Node& node);
    void exitNode(Node& node);
    void nodeIdChanged(Node& node, NodeId previous);
    void nodeGroupsChanged(Node& node, std::span<const std::string> previous);

    // Участие компонента в игре, см. ComponentLifecycle.
    void activate(Component& component);
    void deactivate(Component& component);
    void stopComponent(Component& component);

    void destroyNow(Node& node);

    // Системам: ветка node сменила родителя, активность или слой, или
    // компонент узла включили или выключили (SceneSystem::onBranchChanged).
    void branchChanged(Node& node);

    const EngineServices& m_services;
    GameTime m_time;
    ComponentLifecycle m_lifecycle{m_services};
    ComponentIndex m_components;
    NodeIndex m_nodes;
    bool m_playing = false;
    TreeChangeQueue m_treeChanges;
    std::unique_ptr<Node> m_root;
    // Создаются последними: конструктор системы может обратиться к сцене.
    // Дерево к их уничтожению уже пусто (см. ~Scene), так что компоненты,
    // выходя из сцены, системы ещё застают.
    SceneSystems m_systems{*this, m_services.registry()};
};

} // namespace yqlora
