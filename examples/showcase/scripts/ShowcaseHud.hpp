#pragma once

// Интерфейс витрины поверх игры: полоска здоровья игрока, красная вспышка
// по краям при уроне, заливка экрана (под водой), счётчик монеток,
// подсказки и затемнение при переходе между сценами. Стоит на холсте HUD;
// дети холста - Flash, Tint, HealthBar, Coins, Hint, Crosshair и Fade.

#include <yqlora/resource/ResourceKinds.hpp>
#include <yqlora/scripting/Script.hpp>

#include <functional>
#include <string>

class ShowcaseHud : public yqlora::Script {
public:
    YQLORA_SCRIPT(ShowcaseHud)

    // Звон монетки при сборе: плоский, как звук интерфейса.
    yqlora::Ref<yqlora::AudioClipAsset> coinSound;

    YQLORA_FIELDS(field("coinSound", &ShowcaseHud::coinSound).tooltip("The clip played when a coin is picked"))

    // Подсказка внизу экрана на seconds секунд; text - ключ перевода игры.
    void showHint(const std::string& text, float seconds);

    // Заливка всего экрана цветом color с его прозрачностью; альфа 0 - нет.
    void setTint(const yqlora::Vec4& color);

    // Экран темнеет за seconds, затем зовётся done (переход в другую сцену).
    void fadeOut(float seconds, std::function<void()> done);

    // HUD этой сцены; nullptr - его нет.
    static ShowcaseHud* of(const yqlora::Scene& scene);

protected:
    void onStart() override;
    void onUpdate(float deltaSeconds) override;

private:
    void updateCoins();

    int m_coins = 0;
    float m_flash = 0.0f;
    float m_hintLeft = 0.0f;
    // Затемнение: 1 - чёрный экран; к чему идёт и с какой скоростью в секунду.
    float m_fade = 1.0f;
    float m_fadeTarget = 0.0f;
    float m_fadeSpeed = 1.0f;
    std::function<void()> m_fadeDone;
};
