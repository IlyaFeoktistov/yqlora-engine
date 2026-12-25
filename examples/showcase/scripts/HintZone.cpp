// Подсказка, когда игрок входит в зону: триггеры узла, текст - ключ перевода.

#include "ShowcaseHud.hpp"

#include <yqlora/gameplay/TriggerWatch.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>

#include <string>

namespace {

constexpr float kDefaultHintSeconds = 6.0f;

class HintZone : public yqlora::Script {
public:
    YQLORA_SCRIPT(HintZone)

    std::string text;
    float seconds = kDefaultHintSeconds;

    YQLORA_FIELDS(
        field("text", &HintZone::text).tooltip("Translation key of the hint"),
        field("seconds", &HintZone::seconds).range(0.5f, 60.0f).tooltip("How long the hint stays")
    )

protected:
    void onEnable() override
    {
        m_watch.start(*this, [this](yqlora::NodeRef other) {
            const yqlora::Node* node = scene().find(other);
            if (!node || !node->isInGroup("player")) {
                return;
            }
            if (ShowcaseHud* hud = ShowcaseHud::of(scene())) {
                hud->showHint(text, seconds);
            }
        });
    }

    void onDisable() override
    {
        m_watch.stop();
    }

private:
    yqlora::TriggerWatch m_watch;
};

YQLORA_REGISTER_SCRIPT(HintZone).requiresNode<yqlora::Node3D>();

} // namespace
