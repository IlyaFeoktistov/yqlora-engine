// Показывает в окне игры гизмо навигации: запечённые карты и агентов с их
// путями, а с perception - и восприятие (конусы зрения, цели, шумы). Для
// комнат витрины, где навигацию и ИИ видно с первого взгляда.

#include <yqlora/ai/AiDebug.hpp>
#include <yqlora/debug/DebugDraw.hpp>
#include <yqlora/navigation/NavigationDebug.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

namespace {

class NavigationGizmos : public yqlora::Script {
public:
    YQLORA_SCRIPT(NavigationGizmos)

    bool perception = false;

    YQLORA_FIELDS(
        field("perception", &NavigationGizmos::perception).tooltip("Show sight cones, targets and noises too")
    )

protected:
    void onStart() override
    {
        for (const std::string_view channel : yqlora::kNavigationDebugChannels) {
            debugDraw().showChannel(channel);
        }
        if (perception) {
            for (const std::string_view channel : yqlora::kAiDebugChannels) {
                debugDraw().showChannel(channel);
            }
        }
    }
};

} // namespace

YQLORA_REGISTER_SCRIPT(NavigationGizmos);
