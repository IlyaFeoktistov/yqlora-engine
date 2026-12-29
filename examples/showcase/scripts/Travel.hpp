#pragma once

// Переход между сценами витрины: глобальный узел (живёт всю игру), который
// помнит, у какого узла новой сцены встать игроку. Портал записывает место,
// Arrival на игроке новой сцены забирает его.

#include <yqlora/scripting/Script.hpp>

#include <string>

class Travel : public yqlora::Script {
public:
    YQLORA_SCRIPT(Travel)

    // Имя узла уровня, у которого встаёт игрок; пусто - на своём месте.
    std::string arrival;

    YQLORA_FIELDS(field("arrival", &Travel::arrival).tooltip("The node of the next level the player appears at"))

    // Переход игры; nullptr - глобального узла нет (сцена открыта сама).
    static Travel* of(const yqlora::Scene& scene);
};
