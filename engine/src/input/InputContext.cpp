#include "yqlora/input/InputContext.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/input/InputContexts.hpp"
#include "yqlora/input/InputSettings.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora {

InputContext::InputContext()
    : m_groups{std::string(kGameplayInputGroup), std::string(kCameraInputGroup)}
{
}

void InputContext::onEnable()
{
    if (const Scene* scene = owner()->scene()) {
        scene->services().inputContexts().add(*this);
    }
}

void InputContext::onDisable()
{
    if (const Scene* scene = owner()->scene()) {
        scene->services().inputContexts().remove(*this);
    }
}

} // namespace yqlora
