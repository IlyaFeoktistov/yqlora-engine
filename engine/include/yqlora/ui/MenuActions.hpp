#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/Prefab.hpp"
#include "yqlora/scene/SceneRequests.hpp"

#include <string>

namespace yqlora {

class UiScreens;

// Готовые действия меню для событий кнопок, без своего кода: загрузить
// сцену, открыть или закрыть экран, выйти из игры. Каждой кнопке - свой
// MenuActions с её полями, событие onPressed кнопки зовёт нужный метод.
// С openOnAction компонент сам открывает экран по действию ввода (меню
// паузы по Pause), если ни один экран не открыт.
class YQLORA_API MenuActions final : public Component {
public:
    YQLORA_TYPE(MenuActions, Component)

    // Сцена для loadScene; inBackground - читать её в фоне (loadAsync).
    Ref<SceneFile> targetScene;
    bool inBackground = false;
    // Экран для openScreen: префаб или узел под холстом (screenNode важнее).
    Ref<Prefab> screen;
    NodeRef screenNode;
    // Действие ввода, по которому открывается экран; пусто - не открывается.
    std::string openOnAction;

    void loadScene();
    void openScreen();
    // Закрыть верхний экран (продолжить игру из меню паузы).
    void closeScreen();
    void closeAllScreens();
    void quitGame();

protected:
    void onUpdate(float deltaSeconds) override;

private:
    // Стек экранов холста, на котором стоит этот узел, а вне холста - первый
    // в сцене; nullptr - его нет.
    UiScreens* screens() const;
};

} // namespace yqlora
