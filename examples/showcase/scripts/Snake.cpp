// Змея: бегущая волна изгибов по PhysicsChain, мышцы гнут цепь, а сцепление
// с землёй толкает её вперёд.

#include <yqlora/physics/PhysicsChain.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <cmath>
#include <vector>

namespace {

class Snake : public yqlora::Script {
public:
    YQLORA_SCRIPT(Snake)

    float amplitude = 35.0f;
    float frequency = 1.2f;
    float wavelength = 6.0f;

    YQLORA_FIELDS(
        field("amplitude", &Snake::amplitude).min(0.0f).tooltip("Largest bend of a joint, degrees"),
        field("frequency", &Snake::frequency).min(0.0f).tooltip("Waves per second"),
        field("wavelength", &Snake::wavelength).min(1.0f).tooltip("Joints per wave")
    )

protected:
    void onFixedUpdate(float stepSeconds) override
    {
        auto* chain = node().getComponent<yqlora::PhysicsChain>();
        if (!chain) {
            return;
        }
        m_time += stepSeconds;
        constexpr float kTwoPi = 6.2831853f;
        std::vector<yqlora::Vec2> bends(static_cast<std::size_t>(chain->segments() - 1));
        for (std::size_t i = 0; i < bends.size(); ++i) {
            const float phase = kTwoPi * (frequency * m_time - static_cast<float>(i) / wavelength);
            bends[i] = {amplitude * std::sin(phase), 0.0f};
        }
        chain->setBends(bends);
    }

private:
    float m_time = 0.0f;
};

YQLORA_REGISTER_SCRIPT(Snake).requiresNode<yqlora::Node3D>().requiresComponent<yqlora::PhysicsChain>();

} // namespace
