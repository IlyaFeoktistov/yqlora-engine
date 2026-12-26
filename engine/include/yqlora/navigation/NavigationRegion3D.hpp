#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/Layers.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <string>

namespace yqlora {

// Агент, под которого печётся карта по умолчанию, - персонаж с
// CharacterController по умолчанию: радиус 0.4 м, рост 1.8 м, склон до 45
// градусов, ступенька до 0.3 м.
inline constexpr float kDefaultNavigationAgentRadius = 0.4f;
inline constexpr float kDefaultNavigationAgentHeight = 1.8f;
inline constexpr float kDefaultNavigationMaxSlope = 45.0f;
inline constexpr float kDefaultNavigationStepHeight = 0.3f;
// Клетка по горизонтали - треть радиуса: проходы шириной в агента не
// теряются. По вертикали - треть ступеньки.
inline constexpr float kDefaultNavigationCellSize = kDefaultNavigationAgentRadius / 3.0f;
inline constexpr float kDefaultNavigationCellHeight = kDefaultNavigationStepHeight / 3.0f;
// Сторона тайла в клетках: около 6 м при клетке по умолчанию.
inline constexpr int kDefaultNavigationTileCells = 48;

// Область навигации: неподвижные коллайдеры её ветки (то, на чём персонаж
// может стоять) печётся в карту map для агента с этими размерами. Карту
// печёт редактор (bakeNavigation в библиотеке импорта), игра её только
// грузит; без карты пути не находятся. Запросы - у NavigationWorld сцены.
class YQLORA_API NavigationRegion3D : public Node3D {
public:
    explicit NavigationRegion3D(std::string name = "NavigationRegion3D");

    YQLORA_TYPE(NavigationRegion3D, Node3D)

    float agentRadius = kDefaultNavigationAgentRadius;
    float agentHeight = kDefaultNavigationAgentHeight;
    // Самый крутой проходимый склон, градусы.
    float maxSlope = kDefaultNavigationMaxSlope;
    // Самая высокая ступенька, на которую агент шагает.
    float stepHeight = kDefaultNavigationStepHeight;
    float cellSize = kDefaultNavigationCellSize;
    float cellHeight = kDefaultNavigationCellHeight;
    int tileCells = kDefaultNavigationTileCells;
    // Слои коллайдеров, по которым ходят.
    LayerMask layers = kAllLayers;
    Ref<NavigationMeshAsset> map;

protected:
    void onEnterScene() override;
    void onExitScene() override;
};

} // namespace yqlora
