#pragma once

#include "yqlora/input/Cursor.hpp"
#include "yqlora/input/Input.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

namespace yqlora {

class EngineServices;
class Scene;

} // namespace yqlora

namespace yqlora::editor {

// Игра в редакторе: дерево игры с копией редактируемой сцены, которое живёт
// от Play до Stop.
// Сама редактируемая сцена во время игры не меняется. У копии свой ввод: она
// видит нажатия, только пока окно игры в фокусе, так что клавиши, набранные
// в инспекторе, не двигают игрока.
class PlayMode {
public:
    PlayMode();
    ~PlayMode();

    PlayMode(const PlayMode&) = delete;
    PlayMode& operator=(const PlayMode&) = delete;

    // Запускает игру: дерево игры с глобальными узлами и копией source
    // уровнем (SceneRequests::start). file - файл source, из него уровень
    // грузится заново по reload; 0 - сцена ещё не сохранена. false, если игра
    // уже идёт или копию сделать не удалось.
    bool start(const Scene& source, ResourceId file);

    // Останавливает игру и выбрасывает копию.
    void stop();

    void setPaused(bool paused);

    bool playing() const
    {
        return m_scene != nullptr;
    }

    bool paused() const
    {
        return m_paused;
    }

    // Сцене пора обновляться: игра идёт и не на паузе.
    bool running() const
    {
        return playing() && !m_paused;
    }

    // Окно игры в фокусе: со следующего кадра игра видит ввод. Вернувшийся
    // фокус снова отдаёт игре курсор, отпущенный по Escape.
    void setInputFocused(bool focused);

    // Окно игры держит ввод: горячие клавиши редактора не срабатывают.
    bool inputFocused() const
    {
        return m_inputFocused;
    }

    // Щелчок по картинке игры: курсор, отпущенный по Escape, снова у игры.
    void recaptureCursor()
    {
        m_cursorReleased = false;
    }

    // Курсор, который редактор ставит своему окну: какой просит игра, пока
    // окно игры в фокусе и курсор не отпущен по Escape; иначе видимый,
    // чтобы из игры можно было выйти в редактор.
    CursorMode windowCursor() const;

    // Где окно игры: левый верхний угол и размер в точках окна редактора,
    // pixelScale - пикселей в точке. Курсор игры считается от этого угла, как
    // в окне собранной игры, а интерфейс игрока получает его в пикселях.
    void setView(const Vec2& origin, const Vec2& size, float pixelScale)
    {
        m_view = View{origin, size, pixelScale};
    }

    // Поле ввода интерфейса игры в фокусе, пока окно игры в фокусе: окну
    // редактора нужен ввод текста.
    bool wantsTextInput() const;

    // input - ввод приложения за этот кадр.
    void update(float deltaSeconds, const Input& input);

    // Копия для игры; nullptr, пока игры нет.
    Scene* scene()
    {
        return m_scene.get();
    }

    const Scene* scene() const
    {
        return m_scene.get();
    }

    // Игра попросила закончиться (SceneRequests::quit): Play пора остановить.
    bool quitRequested() const;

private:
    // Записывает выбор игрока копии, если он изменился.
    void saveChoices();

    // Что видит игра: ввод приложения или, без фокуса, ничего не нажато.
    Input m_input;
    // Службы копии: как у редактируемой сцены, но со своим вводом. Живут
    // дольше сцены, она хранит ссылку на них.
    std::unique_ptr<EngineServices> m_services;
    std::unique_ptr<Scene> m_scene;
    // Выбор игрока копии (экран, графика) и его ревизия в файле: пусто - без
    // проекта, хранить негде.
    std::filesystem::path m_choicesFile;
    std::uint64_t m_choicesRevision = 0;
    bool m_paused = false;
    bool m_inputFocused = false;
    bool m_cursorReleased = false;
    struct View {
        Vec2 origin{0.0f};
        Vec2 size{0.0f};
        float pixelScale = 1.0f;
    };
    std::optional<View> m_view;
};

} // namespace yqlora::editor
