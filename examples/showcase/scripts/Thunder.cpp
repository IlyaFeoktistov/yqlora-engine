// Гроза вдали: раз в interval секунд солнце вспыхивает, а гром из точки за
// distance метров приходит позже, с задержкой по скорости звука, и глухим:
// воздух по дороге съел высокие частоты.

#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/audio/SpatialSound.hpp>
#include <yqlora/render/Light3D.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

namespace {

constexpr float kDefaultInterval = 12.0f;
constexpr float kDefaultDistance = 400.0f;
// Вспышка: во сколько раз ярче солнце и сколько длится, с.
constexpr float kFlashBoost = 8.0f;
constexpr float kFlashSeconds = 0.15f;
// Гром слышен далеко: полная громкость до 100 м, тише - до 2 км.
constexpr float kThunderNear = 100.0f;
constexpr float kThunderFar = 2000.0f;

class Thunder : public yqlora::Script {
public:
    YQLORA_SCRIPT(Thunder)

    yqlora::Ref<yqlora::AudioClipAsset> sound;
    yqlora::NodeRef light;
    float interval = kDefaultInterval;
    float distance = kDefaultDistance;

    YQLORA_FIELDS(
        field("sound", &Thunder::sound).tooltip("The clip of the thunder"),
        field("light", &Thunder::light).tooltip("The light that flashes, usually the sun"),
        field("interval", &Thunder::interval).range(2.0f, 120.0f).tooltip("Seconds between strikes"),
        field("distance", &Thunder::distance).range(10.0f, 2000.0f).tooltip("How far the strike is, m")
    )

protected:
    void onStart() override
    {
        // Первая гроза - скоро, чтобы не ждать целый интервал.
        m_wait = interval * 0.25f;
    }

    void onUpdate(float deltaSeconds) override
    {
        auto* lamp = dynamic_cast<yqlora::Light3D*>(scene().find(light));
        if (m_flashLeft > 0.0f) {
            m_flashLeft -= deltaSeconds;
            if (m_flashLeft <= 0.0f && lamp) {
                lamp->setIntensity(m_intensity);
            }
        }
        m_wait -= deltaSeconds;
        if (m_wait > 0.0f) {
            return;
        }
        m_wait = interval;
        if (lamp) {
            m_intensity = lamp->intensity();
            lamp->setIntensity(m_intensity * kFlashBoost);
            m_flashLeft = kFlashSeconds;
        }
        yqlora::SpatialSound far;
        far.minDistance = kThunderNear;
        far.maxDistance = kThunderFar;
        far.speedOfSoundDelay = true;
        far.occlusion = false;
        const yqlora::Vec3 strike = node3D().worldPosition() + yqlora::Vec3{distance, 0.0f, -distance} * 0.7071f;
        audio().playOneShot(sound, strike, yqlora::kEffectsBus, 1.0f, far);
    }

private:
    float m_wait = 0.0f;
    float m_flashLeft = 0.0f;
    float m_intensity = 0.0f;
};

YQLORA_REGISTER_SCRIPT(Thunder).requiresNode<yqlora::Node3D>();

} // namespace
