// Звук ветра по самому ветру: громкость зацикленного источника узла следует
// за скоростью ветра у слушателя (WindSystem::velocityAt), поэтому порывы и
// взрывы ветра слышны тогда же, когда гнётся трава. Сам ветер звука не
// делает: это правило игры, которое читает поле ветра.

#include <yqlora/audio/AudioSource.hpp>
#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>
#include <yqlora/wind/WindSystem.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace {

constexpr float kDefaultFullSpeed = 12.0f;
constexpr float kDefaultMaxVolume = 0.8f;
// Секунды, за которые громкость догоняет ветер: без этого она дёргалась бы
// за каждым вихрем.
constexpr float kDefaultSmoothing = 0.15f;

class WindSound : public yqlora::Script {
public:
    YQLORA_SCRIPT(WindSound)

    float fullSpeed = kDefaultFullSpeed;
    float maxVolume = kDefaultMaxVolume;
    float smoothing = kDefaultSmoothing;

    YQLORA_FIELDS(
        field("fullSpeed", &WindSound::fullSpeed).min(0.1f).tooltip("Wind speed at the listener for full volume, m/s"),
        field("maxVolume", &WindSound::maxVolume).range(0.0f, 1.0f).tooltip("Volume at full wind"),
        field("smoothing", &WindSound::smoothing).min(0.0f).tooltip("Seconds the volume takes to follow the wind")
    )

protected:
    void onStart() override
    {
        m_source = node().getComponent<yqlora::AudioSource>();
        if (m_source) {
            m_source->setLoop(true);
            m_source->setVolume(0.0f);
            m_source->play();
        }
    }

    void onUpdate(float deltaSeconds) override
    {
        if (!m_source) {
            return;
        }
        const float speed = glm::length(wind().velocityAt(audio().listenerPosition()));
        const float target = maxVolume * std::clamp(speed / fullSpeed, 0.0f, 1.0f);
        const float follow = smoothing > 0.0f ? 1.0f - std::exp(-deltaSeconds / smoothing) : 1.0f;
        m_volume += (target - m_volume) * follow;
        m_source->setVolume(m_volume);
    }

private:
    yqlora::AudioSource* m_source = nullptr;
    float m_volume = 0.0f;
};

YQLORA_REGISTER_SCRIPT(WindSound).requiresNode<yqlora::Node3D>().requiresComponent<yqlora::AudioSource>();

} // namespace
