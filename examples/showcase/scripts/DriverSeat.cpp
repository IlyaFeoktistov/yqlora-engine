// Место водителя: взаимодействие с машиной (Interactable на её узле) сажает
// игрока за руль - игрок пропадает, контекст ввода машины пускает вождение,
// камера переходит на риг rig, который смотрит на машину. Та же клавиша
// взаимодействия высаживает игрока у двери (exitOffset в осях машины).

#include <yqlora/camera/CameraRig.hpp>
#include <yqlora/gameplay/VehicleController.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputContext.hpp>
#include <yqlora/math/Pose.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <cstdint>

namespace {

constexpr const char* kInteractAction = "Interact";
// Риг машины во время езды выше всех ригов игрока, а без неё - ниже.
constexpr int kDrivingRigPriority = 100;
constexpr int kParkedRigPriority = -1;

class DriverSeat : public yqlora::Script {
public:
    YQLORA_SCRIPT(DriverSeat)

    yqlora::NodeRef rig;
    yqlora::Vec3 exitOffset{-2.0f, 0.0f, 0.0f};

    YQLORA_FIELDS(
        field("rig", &DriverSeat::rig).tooltip("The camera rig that follows the vehicle while driving"),
        field("exitOffset", &DriverSeat::exitOffset).tooltip("Where the driver steps out, in the vehicle's axes")
    )

    // Сесть за руль (interactor - узел игрока) или выйти.
    void enter(yqlora::NodeRef interactor)
    {
        if (m_handledFrame == time().frame() || m_driver.id != 0) {
            return;
        }
        yqlora::Node* player = scene().find(interactor);
        if (!player) {
            return;
        }
        m_handledFrame = time().frame();
        m_driver = interactor;
        player->setActive(false);
        setDriving(true);
    }

    void leave()
    {
        yqlora::Node* player = scene().find(m_driver);
        m_driver = {};
        setDriving(false);
        auto* walker = dynamic_cast<yqlora::Node3D*>(player);
        const auto* car = dynamic_cast<const yqlora::Node3D*>(&node());
        if (!walker || !car) {
            return;
        }
        const yqlora::Pose pose = yqlora::poseOf(car->worldMatrix());
        walker->setWorldPosition(pose.position + pose.rotation * exitOffset);
        walker->setActive(true);
    }

    bool driving() const
    {
        return m_driver.id != 0;
    }

protected:
    void onStart() override
    {
        setDriving(false);
    }

    void onUpdate(float /*deltaSeconds*/) override
    {
        if (driving() && m_handledFrame != time().frame() && input().wasActionPressed(kInteractAction)) {
            m_handledFrame = time().frame();
            leave();
        }
    }

private:
    void setDriving(bool on)
    {
        if (auto* controller = node().getComponent<yqlora::VehicleController>()) {
            controller->setInputEnabled(on);
        }
        if (auto* context = node().getComponent<yqlora::InputContext>()) {
            context->setEnabled(on);
        }
        yqlora::Node* rigNode = scene().find(rig);
        if (auto* camera = rigNode ? rigNode->getComponent<yqlora::CameraRig>() : nullptr) {
            camera->setPriority(on ? kDrivingRigPriority : kParkedRigPriority);
        }
    }

    yqlora::NodeRef m_driver;
    // Кадр, в котором нажатие уже обработано: E и сажает, и высаживает.
    std::uint64_t m_handledFrame = 0;
};

YQLORA_REGISTER_SCRIPT(DriverSeat)
    .requiresNode<yqlora::Node3D>()
    .method("enter", &DriverSeat::enter, {{"interactor"}})
    .method("leave", &DriverSeat::leave)
    .method("driving", &DriverSeat::driving);

} // namespace
