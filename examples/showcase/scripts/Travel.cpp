#include "Travel.hpp"

#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>

#include <string>

Travel* Travel::of(const yqlora::Scene& scene)
{
    for (Travel* travel : scene.components<Travel>()) {
        return travel;
    }

    return nullptr;
}

YQLORA_REGISTER_SCRIPT(Travel);

namespace {

// Кнопка, после которой игра уходит в другую сцену (назад из стратегии):
// note() запоминает в Travel, у какого узла новой сцены встать игроку.
class TravelNote : public yqlora::Script {
public:
    YQLORA_SCRIPT(TravelNote)

    std::string arrival;

    YQLORA_FIELDS(field("arrival", &TravelNote::arrival).tooltip("The node of the next level the player appears at"))

    void note()
    {
        if (Travel* travel = Travel::of(scene())) {
            travel->arrival = arrival;
        }
    }
};

YQLORA_REGISTER_SCRIPT(TravelNote).method("note", &TravelNote::note);

} // namespace
