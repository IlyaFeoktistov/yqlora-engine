// Приманка: её Perceivable включён, только пока игрок держит её в руках
// (Carrier). Лежащую морковку кролики не замечают, поднятую - идут следом.

#include "Carrier.hpp"

#include <yqlora/ai/Perceivable.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

namespace {

constexpr const char* kPlayerGroup = "player";

class Bait : public yqlora::Script {
public:
    YQLORA_SCRIPT(Bait)

protected:
    void onUpdate(float /*deltaSeconds*/) override
    {
        bool held = false;
        for (yqlora::Node* player : scene().group(kPlayerGroup)) {
            const auto* carrier = player->getComponent<Carrier>();
            held = held || (carrier && carrier->held().id == node().id());
        }
        if (auto* smell = node().getComponent<yqlora::Perceivable>(); smell && smell->enabled() != held) {
            smell->setEnabled(held);
        }
    }
};

} // namespace

YQLORA_REGISTER_SCRIPT(Bait).requiresComponent<yqlora::Perceivable>();
