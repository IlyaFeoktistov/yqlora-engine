// Под водой всё глухо: пока игрок в триггере узла (у дна бассейна), у шин
// buses включён их фильтр низких частот (LowPass из раздела Audio, там он
// выключен). При входе и выходе там, где игрок пересёк воду, плещет splash
// с брызгами эмиттера splashEffect. Экран синеет, пока под водой камера:
// узел - середина дна, вода - waterSize по X и Z до высоты surface.

#include "ShowcaseHud.hpp"

#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/gameplay/TriggerWatch.hpp>
#include <yqlora/particles/ParticleEmitter.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/render/RenderSystem.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace {

constexpr float kDefaultCutoff = 500.0f;
// Брызг за всплеск и цвет воды поверх экрана.
constexpr int kSplashDrops = 40;
constexpr yqlora::Vec4 kWaterTint{0.05f, 0.25f, 0.45f, 0.35f};

class Underwater : public yqlora::Script {
public:
    YQLORA_SCRIPT(Underwater)

    std::vector<std::string> buses{std::string(yqlora::kEffectsBus), std::string(yqlora::kMusicBus)};
    float cutoff = kDefaultCutoff;
    yqlora::Ref<yqlora::AudioClipAsset> splash;
    yqlora::NodeRef splashEffect;
    float surface = 0.0f;
    yqlora::Vec3 waterSize{6.0f, 2.0f, 6.0f};

    YQLORA_FIELDS(
        field("buses", &Underwater::buses).tooltip("Buses that sound muffled under water"),
        field("cutoff", &Underwater::cutoff).range(50.0f, 5000.0f).tooltip("Frequency above which sound is cut, Hz"),
        field("splash", &Underwater::splash).tooltip("The clip played on the way in and out"),
        field("splashEffect", &Underwater::splashEffect)
            .tooltip("A particle emitter that bursts on the way in and out"),
        field("surface", &Underwater::surface).tooltip("Height of the water surface in the world, m"),
        field("waterSize", &Underwater::waterSize).tooltip("Size of the water along X and Z around the node, m")
    )

protected:
    void onEnable() override
    {
        m_watch.start(*this, {});
    }

    void onDisable() override
    {
        m_watch.stop();
        muffle(false);
        tint(false);
    }

    void onUpdate(float) override
    {
        tint(cameraUnderwater());
        const yqlora::Node3D* player = nullptr;
        for (const yqlora::NodeRef& other : m_watch.inside()) {
            const auto* found = dynamic_cast<const yqlora::Node3D*>(scene().find(other));
            if (found && found->isInGroup("player")) {
                player = found;
            }
        }
        if (player != nullptr) {
            m_lastPlayer = player->worldPosition();
        }
        if ((player != nullptr) == m_under) {
            return;
        }
        muffle(player != nullptr);
        // Там, где игрок пересёк воду, на её поверхности.
        const yqlora::Vec3 at{m_lastPlayer.x, surface, m_lastPlayer.z};
        audio().playOneShot(splash, at);
        auto* effect = dynamic_cast<yqlora::Node3D*>(scene().find(splashEffect));
        if (auto* emitter = effect ? effect->getComponent<yqlora::ParticleEmitter>() : nullptr) {
            effect->setWorldPosition(at);
            emitter->emit(kSplashDrops);
        }
    }

private:
    bool cameraUnderwater() const
    {
        const auto* render = scene().system<yqlora::RenderSystem>();
        const yqlora::Camera3D* camera = render ? render->mainCamera() : nullptr;
        if (!camera) {
            return false;
        }
        const yqlora::Vec3 eye = camera->worldPosition();
        const yqlora::Vec3 center = node3D().worldPosition();

        return eye.y < surface && eye.y > center.y && std::abs(eye.x - center.x) < waterSize.x * 0.5f
               && std::abs(eye.z - center.z) < waterSize.z * 0.5f;
    }

    void tint(bool under)
    {
        if (under == m_tinted) {
            return;
        }
        m_tinted = under;
        if (ShowcaseHud* hud = ShowcaseHud::of(scene())) {
            hud->setTint(under ? kWaterTint : yqlora::Vec4(0.0f));
        }
    }

    // Фильтр каждой шины - первый её LowPass.
    void muffle(bool under)
    {
        m_under = under;
        for (const std::string& bus : buses) {
            for (std::size_t i = 0;; ++i) {
                auto effect = audio().busEffect(bus, i);
                if (!effect) {
                    break;
                }
                if (effect->type == yqlora::AudioEffectType::LowPass) {
                    effect->enabled = under;
                    effect->cutoff = cutoff;
                    audio().setBusEffect(bus, i, *effect);
                    break;
                }
            }
        }
    }

    yqlora::TriggerWatch m_watch;
    bool m_under = false;
    bool m_tinted = false;
    yqlora::Vec3 m_lastPlayer{0.0f};
};

YQLORA_REGISTER_SCRIPT(Underwater).requiresNode<yqlora::Node3D>();

} // namespace
