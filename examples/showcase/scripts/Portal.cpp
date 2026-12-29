// Портал: игрок входит в его триггеры - экран темнеет и грузится сцена target.

#include "ShowcaseHud.hpp"
#include "Travel.hpp"

#include <yqlora/gameplay/TriggerWatch.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneRequests.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>

#include <string>

namespace {

constexpr float kFadeSeconds = 0.6f;

class Portal : public yqlora::Script {
public:
    YQLORA_SCRIPT(Portal)

    yqlora::Ref<yqlora::SceneFile> target;
    // Узел сцены target, у которого встаёт игрок (Travel); пусто - начало сцены.
    std::string arrival;

    YQLORA_FIELDS(
        field("target", &Portal::target).tooltip("The scene the portal leads to"),
        field("arrival", &Portal::arrival).tooltip("The node of the target scene the player appears at")
    )

    void enter()
    {
        if (m_entered || target.id == 0) {
            return;
        }
        m_entered = true;
        if (Travel* travel = Travel::of(scene())) {
            travel->arrival = arrival;
        }
        const auto go = [this] {
            scenes().loadAsync(target);
        };
        if (ShowcaseHud* hud = ShowcaseHud::of(scene())) {
            hud->fadeOut(kFadeSeconds, go);
        } else {
            go();
        }
    }

protected:
    void onEnable() override
    {
        m_watch.start(*this, [this](yqlora::NodeRef other) {
            const yqlora::Node* node = scene().find(other);
            if (node && node->isInGroup("player")) {
                enter();
            }
        });
    }

    void onDisable() override
    {
        m_watch.stop();
    }

private:
    yqlora::TriggerWatch m_watch;
    bool m_entered = false;
};

YQLORA_REGISTER_SCRIPT(Portal).requiresNode<yqlora::Node3D>().method("enter", &Portal::enter);

} // namespace
