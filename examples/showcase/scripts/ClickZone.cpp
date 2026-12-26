// Зона ходьбы по щелчку: пока игрок внутри, его PlayerController ходит туда,
// куда щёлкнули, а курсор виден; вышел - снова клавиши и обзор мышью.

#include <yqlora/gameplay/PlayerController.hpp>
#include <yqlora/gameplay/TriggerWatch.hpp>
#include <yqlora/input/InputContext.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <algorithm>

namespace {

class ClickZone : public yqlora::Script {
public:
    YQLORA_SCRIPT(ClickZone)

protected:
    void onEnable() override
    {
        m_watch.start(*this, [this](yqlora::NodeRef other) {
            yqlora::Node* entered = scene().find(other);
            if (entered && entered->isInGroup("player")) {
                m_inside = other;
                setClicking(*entered, true);
            }
        });
    }

    void onUpdate(float /*deltaSeconds*/) override
    {
        const auto inside = m_watch.inside();
        if (m_inside.id != 0 && std::ranges::find(inside, m_inside) == inside.end()) {
            if (yqlora::Node* player = scene().find(m_inside)) {
                setClicking(*player, false);
            }
            m_inside = {};
        }
    }

    void onDisable() override
    {
        m_watch.stop();
    }

private:
    static void setClicking(yqlora::Node& player, bool clicking)
    {
        if (auto* walker = player.getComponent<yqlora::PlayerController>()) {
            walker->setClickToMove(clicking);
        }
        if (auto* context = player.getComponent<yqlora::InputContext>()) {
            context->setCursor(clicking ? yqlora::CursorMode::Visible : yqlora::CursorMode::Locked);
        }
    }

    yqlora::TriggerWatch m_watch;
    yqlora::NodeRef m_inside;
};

} // namespace

YQLORA_REGISTER_SCRIPT(ClickZone).requiresNode<yqlora::Node3D>();
