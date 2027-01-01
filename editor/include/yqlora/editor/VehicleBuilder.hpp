#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/scene/Node.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace yqlora::editor {

class EditorSession;
struct SnapSettings;

// Заготовки машины в окне "Создать > Транспорт": размеры, масса, двигатель
// и колёса, с которыми машина сразу едет.
enum class VehiclePreset : std::uint8_t {
    Car,
    Truck,
    Motorcycle,
    Tank,
};

struct VehicleSettings {
    std::string name = "Vehicle";
    VehiclePreset preset = VehiclePreset::Car;
};

// Машина по заготовке: тело (RigidBody, BoxCollider, Vehicle,
// VehicleController), коробка кузова мешем и колёса с моделями-цилиндрами.
std::unique_ptr<Node> buildVehicle(const VehicleSettings& settings);

// Высота узла машины над землёй, на которой её колёса стоят на земле.
float vehicleRideHeight(VehiclePreset preset);

// Ставит машину в точку под взглядом камеры редактора одним шагом истории.
Node* createVehicle(EditorSession& session, const VehicleSettings& settings, const SnapSettings& snap);

} // namespace yqlora::editor

YQLORA_ENUM_NAMES(yqlora::editor::VehiclePreset, "Car", "Truck", "Motorcycle", "Tank")
