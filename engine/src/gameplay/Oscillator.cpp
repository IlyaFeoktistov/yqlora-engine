#include "yqlora/gameplay/Oscillator.hpp"

#include "yqlora/scene/Node3D.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace yqlora {

void Oscillator::setPeriod(float seconds)
{
    m_period = std::max(seconds, 0.0f);
}

void Oscillator::setPhase(float share)
{
    m_phase = std::clamp(share, 0.0f, 1.0f);
}

Pose Oscillator::basePose() const
{
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!node) {
        return {};
    }
    const Pose pose = poseOf(node->worldMatrix());

    return {pose.position - m_shift, pose.rotation * glm::inverse(m_tilt)};
}

Pose Oscillator::poseAt(const Pose& base, float wave) const
{
    return {
        base.position + base.rotation * (m_positionAmplitude * wave),
        base.rotation * Quat(glm::radians(m_rotationAmplitude * wave)),
    };
}

void Oscillator::onUpdate(float deltaSeconds)
{
    auto* node = dynamic_cast<Node3D*>(owner());
    if (!node || m_period <= 0.0f) {
        return;
    }
    const Pose base = basePose();
    m_elapsed = std::fmod(m_elapsed + deltaSeconds, m_period);
    const float wave = std::sin(glm::two_pi<float>() * (m_elapsed / m_period + m_phase));
    const Pose pose = poseAt(base, wave);
    m_shift = pose.position - base.position;
    m_tilt = glm::inverse(base.rotation) * pose.rotation;
    node->setWorldMatrix(worldWithPose(node->worldMatrix(), pose));
}

std::pair<Vec3, Vec3> Oscillator::swingEnds() const
{
    const Pose base = basePose();

    return {poseAt(base, -1.0f).position, poseAt(base, 1.0f).position};
}

} // namespace yqlora
