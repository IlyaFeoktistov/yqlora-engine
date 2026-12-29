// Зона умений игрока: пока он внутри, у него включены скрипты scripts
// (автомат в тире, удары во дворе стражников); вышел - снова выключены. В
// общем мире так кнопка выстрела стреляет только в тире, а в мастерской
// бросает ящик.

#include <yqlora/gameplay/TriggerWatch.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <algorithm>
#include <string>
#include <vector>

namespace {

class AbilityZone : public yqlora::Script {
public:
    YQLORA_SCRIPT(AbilityZone)

    std::vector<std::string> scripts;

    YQLORA_FIELDS(field("scripts", &AbilityZone::scripts).tooltip("Types of the player's scripts on while inside"))

protected:
    void onEnable() override
    {
        m_watch.start(*this, [this](yqlora::NodeRef other) {
            const yqlora::Node* node = scene().find(other);
            if (node && node->isInGroup("player")) {
                m_inside = other;
                setAbilities(true);
            }
        });
    }

    void onUpdate(float /*deltaSeconds*/) override
    {
        const auto inside = m_watch.inside();
        if (m_inside.id != 0 && std::ranges::find(inside, m_inside) == inside.end()) {
            setAbilities(false);
            m_inside = {};
        }
    }

    void onDisable() override
    {
        m_watch.stop();
    }

private:
    void setAbilities(bool on)
    {
        yqlora::Node* player = scene().find(m_inside);
        if (!player) {
            return;
        }
        for (const auto& component : player->components()) {
            if (std::ranges::find(scripts, component->typeName()) != scripts.end()) {
                component->setEnabled(on);
            }
        }
    }

    yqlora::TriggerWatch m_watch;
    yqlora::NodeRef m_inside;
};

YQLORA_REGISTER_SCRIPT(AbilityZone).requiresNode<yqlora::Node3D>();

} // namespace
