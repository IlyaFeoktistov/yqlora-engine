#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"

#include <filesystem>
#include <memory>
#include <string>

union SDL_Event;

namespace yqlora {

class Renderer;
class UiRenderer;

// Интерфейс на Dear ImGui поверх окна: контекст ImGui, файл раскладки окон
// и отрисовка под графический API рендерера. Нужен редактору и инструментам,
// игре без интерфейса он не создаётся.
// Передавать ли событие ImGui, когда у интерфейса отключена мышь
// (ImGuiConfigFlags_NoMouse: мышь у игры). Нажатия кнопок и колесо - нет:
// NoMouse снимает только наведение, и нажатие ImGui считал бы щелчком мимо
// всех окон, а такой щелчок снимает фокус с окна игры - курсор возвращался бы
// на каждый клик. Отпускания - да: кнопка, нажатая до захвата (щелчок по
// картинке игры), иначе залипла бы в интерфейсе.
YQLORA_API bool forwardsToInterface(const SDL_Event& event, bool mouseDisabled);

class UiLayer {
public:
    // layoutFile - где ImGui хранит раскладку окон.
    UiLayer(Renderer& renderer, const std::filesystem::path& layoutFile);
    ~UiLayer();

    UiLayer(const UiLayer&) = delete;
    UiLayer& operator=(const UiLayer&) = delete;

    // Рендерер пересоздают (сменили графический API): отрисовка ImGui уходит
    // вместе со старым и создаётся для нового. Контекст ImGui, окна и
    // раскладка остаются.
    void releaseRenderer();
    void attachRenderer(Renderer& renderer);

    // Курсор перенесли к другому краю окна (см. Window::setMouseWrapping).
    // ImGui сам считает смещение мыши по положению курсора, и перенос выглядел
    // бы для него рывком через всё окно. Подставляет прошлое положение так,
    // чтобы смещение совпало с уже очищенным от переносов.
    void setMouseDelta(const Vec2& position, const Vec2& delta);

    // Событие окна: мышь, клавиши и ввод текста для ImGui (кроме тех, что
    // не пропускает forwardsToInterface).
    void processEvent(const SDL_Event& event);

    // Между ними приложение строит интерфейс кадра вызовами ImGui.
    void beginFrame();
    // Рисует интерфейс поверх окна.
    void endFrame();

private:
    // ImGui хранит только указатель на строку с путём, поэтому она живёт здесь.
    std::string m_layoutFile;
    std::unique_ptr<UiRenderer> m_renderer;
};

} // namespace yqlora
