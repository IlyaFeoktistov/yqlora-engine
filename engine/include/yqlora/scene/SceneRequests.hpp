#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/TypeName.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <memory>
#include <optional>
#include <string_view>

namespace yqlora {

class Node;

// Файл сцены (.yscene) для полей Ref<SceneFile>: такое поле берёт только сцены.
struct SceneFile {
    static constexpr std::string_view kResourceKind = kinds::kScene;
};

// Имя корня дерева игры, который ставит движок.
inline constexpr std::string_view kGameRootName = "Game";

// Смена сцен игры. У игры одно дерево: корень от движка, под ним глобальные
// узлы (префабы из General, живут всю игру) и ветка текущего уровня - сцены
// из файла. Смена сцены заменяет только ветку уровня, поэтому время,
// интерфейс, физика и стек ввода у игры общие.
//
// Смена - после кадра, в котором её попросили, вне кадра: весь кадр идёт со
// старым уровнем, затем каждый его компонент получает onStop, и новый
// уровень встаёт последним ребёнком корня; его компоненты начинают со
// следующего кадра. Масштаб времени принадлежит дереву и при смене не
// сбрасывается.
class YQLORA_API SceneRequests final : public SceneSystem {
public:
    YQLORA_TYPE(SceneRequests, SceneSystem)

    explicit SceneRequests(Scene& scene);
    ~SceneRequests() override;

    // Сменить уровень на scene после этого кадра. Несколько просьб за кадр -
    // действует последняя. Сцена, которая не загрузилась, оставляет прежний
    // уровень, причина в логе.
    void load(const Ref<SceneFile>& scene);

    // Загрузить текущий уровень заново из его файла (начать уровень сначала).
    void reload();

    // Сменить уровень на scene, когда она и всё, на что она ссылается,
    // прочитано в фоне: кадры тем временем идут (экран загрузки
    // анимируется). Смена - после кадра, как у load. load, новая loadAsync
    // или start отменяют ожидание; прочитанное остаётся в кэше ресурсов.
    void loadAsync(const Ref<SceneFile>& scene);

    // Идёт загрузка в фоне (loadAsync).
    bool loading() const
    {
        return m_async != nullptr;
    }

    // Доля прочитанного последней loadAsync, от 0 до 1; не убывает. 1 - ничего
    // не грузится.
    float loadProgress() const
    {
        return m_progress;
    }

    // Закончить игру после этого кадра: собранная игра закрывается, Play в
    // редакторе останавливается.
    void quit()
    {
        m_quit = true;
    }

    bool quitRequested() const
    {
        return m_quit;
    }

    // Смена уже попрошена и ждёт конца кадра.
    bool pending() const
    {
        return m_pending.has_value();
    }

    // Корень ветки текущего уровня; nullptr - уровня нет (игра не начата или
    // его сцена пуста).
    Node* current() const;

    // Файл текущего уровня; id 0 - уровень не из файла (несохранённая сцена в Play).
    Ref<SceneFile> currentScene() const
    {
        return m_currentScene;
    }

    // Для владельца игры (проигрыватель, Play в редакторе): строит дерево
    // игры - корень, глобальные узлы из General, под ними level (nullptr -
    // пустой уровень). Прежнее дерево сцены уничтожается. Вне кадра.
    void start(std::unique_ptr<Node> level, Ref<SceneFile> file);
    // То же с уровнем из файла file; false (причина в логе) - сцена не
    // загрузилась, дерево не тронуто.
    bool start(const Ref<SceneFile>& file);

    void endFrame() override;

private:
    // Корень дерева игры; nullptr - start не вызывали или корень заменили.
    Node* gameRoot() const;
    void replaceLevel(std::unique_ptr<Node> level, Ref<SceneFile> file);

    // Шаг загрузки в фоне: ставит файлы в очередь, обходит ссылки
    // прочитанных, по окончании меняет уровень. Между кадрами.
    void stepAsync();

    struct AsyncLoad;
    std::unique_ptr<AsyncLoad> m_async;
    float m_progress = 1.0f;
    bool m_quit = false;
    NodeId m_root = 0;
    NodeId m_level = 0;
    Ref<SceneFile> m_currentScene;
    std::optional<Ref<SceneFile>> m_pending;
};

} // namespace yqlora
