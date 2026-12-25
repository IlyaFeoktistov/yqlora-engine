#include "ShowcaseHud.hpp"

#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/gameplay/Health.hpp>
#include <yqlora/gameplay/Interactor.hpp>
#include <yqlora/gameplay/Pickup.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/ui/Label.hpp>
#include <yqlora/ui/Panel.hpp>
#include <yqlora/ui/ProgressBar.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

// Вспышка удара: сила при ударе и за сколько секунд гаснет.
constexpr float kFlashStrength = 0.45f;
constexpr float kFlashSeconds = 0.5f;
// Проявление сцены после загрузки.
constexpr float kFadeInSeconds = 0.6f;
constexpr yqlora::Vec4 kFlashColor{0.8f, 0.05f, 0.02f, 1.0f};

template <typename T>
T* child(const yqlora::Node& node, const char* name)
{
    return dynamic_cast<T*>(node.find(name));
}

} // namespace

ShowcaseHud* ShowcaseHud::of(const yqlora::Scene& scene)
{
    for (ShowcaseHud* hud : scene.components<ShowcaseHud>()) {
        return hud;
    }

    return nullptr;
}

void ShowcaseHud::onStart()
{
    m_fade = 1.0f;
    m_fadeTarget = 0.0f;
    m_fadeSpeed = 1.0f / kFadeInSeconds;
    if (yqlora::Node* player = findNode("Player")) {
        if (auto* health = player->getComponent<yqlora::Health>()) {
            health->onDamaged
                .connect(
                    *this,
                    [this](float, yqlora::NodeRef) {
                        m_flash = kFlashStrength;
                    }
                )
                .release();
        }
    }
    for (yqlora::Pickup* pickup : scene().components<yqlora::Pickup>()) {
        pickup->onPicked
            .connect(
                *this,
                [this](yqlora::NodeRef, const std::string&, int amount) {
                    m_coins += amount;
                    updateCoins();
                    yqlora::SpatialSound flat;
                    flat.spatial = 0.0f;
                    audio().playOneShot(coinSound, yqlora::Vec3(0.0f), yqlora::kEffectsBus, 0.7f, flat);
                }
            )
            .release();
    }
    updateCoins();
}

void ShowcaseHud::updateCoins()
{
    if (auto* coins = child<yqlora::Label>(node(), "Coins")) {
        coins->setText(tr("showcase.coins") + " " + std::to_string(m_coins));
    }
}

void ShowcaseHud::showHint(const std::string& text, float seconds)
{
    if (auto* hint = child<yqlora::Label>(node(), "Hint")) {
        hint->setText(tr(text));
        m_hintLeft = seconds;
    }
}

void ShowcaseHud::fadeOut(float seconds, std::function<void()> done)
{
    m_fadeTarget = 1.0f;
    m_fadeSpeed = seconds > 0.0f ? 1.0f / seconds : 1000.0f;
    m_fadeDone = std::move(done);
}

void ShowcaseHud::setTint(const yqlora::Vec4& color)
{
    if (auto* tint = child<yqlora::Panel>(node(), "Tint")) {
        tint->setColor(color);
    }
}

void ShowcaseHud::onUpdate(float deltaSeconds)
{
    // Затемнение и подсказки идут и на паузе игры: по настоящему времени.
    const float real = time().unscaledDelta();
    const yqlora::Node* player = findNode("Player");
    const auto* health = player ? player->getComponent<yqlora::Health>() : nullptr;
    if (auto* bar = child<yqlora::ProgressBar>(node(), "HealthBar"); bar && health) {
        bar->setMaxValue(health->maxHealth());
        bar->setValue(health->health());
    }
    // Точка прицела нужна, только когда предмет берётся по ней.
    const auto* interactor = player ? player->getComponent<yqlora::Interactor>() : nullptr;
    if (auto* crosshair = child<yqlora::Panel>(node(), "Crosshair"); crosshair && interactor) {
        crosshair->setActive(interactor->mode() == yqlora::InteractMode::Look);
    }
    m_flash = std::max(0.0f, m_flash - deltaSeconds * kFlashStrength / kFlashSeconds);
    if (auto* flash = child<yqlora::Panel>(node(), "Flash")) {
        flash->setColor({kFlashColor.r, kFlashColor.g, kFlashColor.b, m_flash});
    }
    if (m_hintLeft > 0.0f) {
        m_hintLeft -= real;
        if (m_hintLeft <= 0.0f) {
            if (auto* hint = child<yqlora::Label>(node(), "Hint")) {
                hint->setText("");
            }
        }
    }
    const float step = m_fadeSpeed * real;
    m_fade = m_fade < m_fadeTarget ? std::min(m_fade + step, m_fadeTarget) : std::max(m_fade - step, m_fadeTarget);
    if (auto* fade = child<yqlora::Panel>(node(), "Fade")) {
        fade->setColor({0.0f, 0.0f, 0.0f, m_fade});
    }
    if (m_fadeDone && m_fade >= m_fadeTarget) {
        auto done = std::move(m_fadeDone);
        m_fadeDone = nullptr;
        done();
    }
}

YQLORA_REGISTER_SCRIPT(ShowcaseHud);
