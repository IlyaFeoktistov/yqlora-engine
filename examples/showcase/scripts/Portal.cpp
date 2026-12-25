// Портал: игрок входит в его триггеры - экран темнеет и грузится сцена target.

#include "ShowcaseHud.hpp"

#include <yqlora/gameplay/TriggerWatch.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneRequests.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>

namespace {

constexpr float kFadeSeconds = 0.6f;

class Portal : public yqlora::Script {
public:
    YQLORA_SCRIPT(Portal)

    yqlora::Ref<yqlora::SceneFile> target;

    YQLORA_FIELDS(field("target", &Portal::target).tooltip("The scene the portal leads to"))

    void enter()
    {
        if (m_entered || target.id == 0) {
            return;
        }
        m_entered = true;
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
