// Игрок встаёт у узла, который назвал портал прошлой сцены (Travel): из
// дождя и с поляны - у их порталов, а не в начале мира.

#include "Travel.hpp"

#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneRequests.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

namespace {

class Arrival : public yqlora::Script {
public:
    YQLORA_SCRIPT(Arrival)

protected:
    void onStart() override
    {
        Travel* travel = Travel::of(scene());
        if (!travel || travel->arrival.empty()) {
            return;
        }
        yqlora::Node* level = scenes().current();
        const auto* point = level ? dynamic_cast<const yqlora::Node3D*>(level->find(travel->arrival)) : nullptr;
        travel->arrival.clear();
        if (point) {
            node3D().setWorldPosition(point->worldPosition());
            node3D().transform().setRotation(point->transform().rotation());
        }
    }
};

YQLORA_REGISTER_SCRIPT(Arrival).requiresNode<yqlora::Node3D>();

} // namespace
