// Точки доски для этого персонажа: ключ keys[i] - положение узла points[i]
// в начале игры. Одно дерево поведения на всех стражников, а посты у
// каждого свои.

#include <yqlora/ai/BehaviorAgent.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <algorithm>
#include <string>
#include <vector>

namespace {

class BlackboardPoints : public yqlora::Script {
public:
    YQLORA_SCRIPT(BlackboardPoints)

    std::vector<std::string> keys;
    std::vector<yqlora::NodeRef> points;

    YQLORA_FIELDS(
        field("keys", &BlackboardPoints::keys).tooltip("Blackboard keys of type Vector3, in the order of the points"),
        field("points", &BlackboardPoints::points).tooltip("Nodes whose positions go to the keys")
    )

protected:
    void onStart() override
    {
        auto* agent = node().getComponent<yqlora::BehaviorAgent>();
        if (!agent) {
            return;
        }
        for (std::size_t i = 0; i < std::min(keys.size(), points.size()); ++i) {
            if (const auto* point = scene().find<yqlora::Node3D>(points[i])) {
                agent->blackboard().set(keys[i], point->worldPosition());
            }
        }
    }
};

} // namespace

YQLORA_REGISTER_SCRIPT(BlackboardPoints).requiresComponent<yqlora::BehaviorAgent>();
