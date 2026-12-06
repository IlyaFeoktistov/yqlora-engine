#include "yqlora/input/InputTypes.hpp"

#include "yqlora/input/InputContext.hpp"
#include "yqlora/input/InputSettings.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"

namespace yqlora {

void registerInputTypes(TypeRegistry& registry)
{
    registry.registerSettings<InputSettings>("input").property("actions", &InputSettings::actions);

    registry.registerComponent<InputContext>()
        .category(std::string(categories::kGameplay))
        .guide(std::string(guides::kGameplay))
        .property("priority", &InputContext::priority, &InputContext::setPriority)
        .property("cursor", &InputContext::cursor, &InputContext::setCursor)
        .property(
            "cursorHoldAction",
            &InputContext::cursorHoldAction,
            &InputContext::setCursorHoldAction,
            PropertyHint::InputActionName
        )
        .property("groups", &InputContext::groups, &InputContext::setGroups, PropertyHint::InputActionGroup)
        .property("blockLower", &InputContext::blockLower, &InputContext::setBlockLower);
}

} // namespace yqlora
