// Показывает в окне игры гизмо навигации: запечённые карты и агентов с их
// путями. Для комнат витрины, где навигацию видно с первого взгляда.

#include <yqlora/debug/DebugDraw.hpp>
#include <yqlora/navigation/NavigationDebug.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

namespace {

class NavigationGizmos : public yqlora::Script {
public:
    YQLORA_SCRIPT(NavigationGizmos)

protected:
    void onStart() override
    {
        for (const std::string_view channel : yqlora::kNavigationDebugChannels) {
            debugDraw().showChannel(channel);
        }
    }
};

} // namespace

YQLORA_REGISTER_SCRIPT(NavigationGizmos);
