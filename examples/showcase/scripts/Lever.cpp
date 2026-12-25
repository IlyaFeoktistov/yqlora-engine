// Рычаг: взаимодействие с ним поднимает и опускает ворота gate - узел со
// SliderJoint, у которого мотор держит положение.

#include <yqlora/physics/Joint.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

namespace {

// Наклон рукояти в двух положениях, градусы.
constexpr float kHandleTilt = 35.0f;

class Lever : public yqlora::Script {
public:
    YQLORA_SCRIPT(Lever)

    yqlora::NodeRef gate;
    float openHeight = 2.4f;

    YQLORA_FIELDS(
        field("gate", &Lever::gate).tooltip("The node with a SliderJoint the lever moves"),
        field("openHeight", &Lever::openHeight).min(0.0f).tooltip("How far the gate opens, m")
    )

    void toggle()
    {
        m_open = !m_open;
        yqlora::Node* target = scene().find(gate);
        if (auto* slider = target ? target->getComponent<yqlora::SliderJoint>() : nullptr) {
            slider->setMotorTarget(m_open ? openHeight : 0.0f);
        }
        if (auto* handle = dynamic_cast<yqlora::Node3D*>(node().find("Handle"))) {
            handle->transform().setRotationDegrees({m_open ? -kHandleTilt : kHandleTilt, 0.0f, 0.0f});
        }
    }

private:
    bool m_open = false;
};

YQLORA_REGISTER_SCRIPT(Lever).requiresNode<yqlora::Node3D>().method("toggle", &Lever::toggle);

} // namespace
