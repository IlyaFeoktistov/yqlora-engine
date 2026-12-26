// Зона другого вида камеры: пока игрок внутри, в эфире риг rig (вид от
// первого лица в хижине, сверху во дворе); вышел - снова fallback. Мышью
// крутит только риг в эфире. Interactor игрока берёт предметы по виду:
// от первого лица - под точкой прицела (Look), иначе - перед собой (Ahead).
// От первого лица камера camera не рисует слои bodyLayers: своё тело
// заслоняло бы вид изнутри.

#include <yqlora/camera/CameraRig.hpp>
#include <yqlora/camera/CameraSystem.hpp>
#include <yqlora/camera/FirstPersonCamera.hpp>
#include <yqlora/camera/LookCamera.hpp>
#include <yqlora/gameplay/Interactor.hpp>
#include <yqlora/gameplay/TriggerWatch.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/scene/Layers.hpp>
#include <yqlora/scene/Node.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>
#include <yqlora/scripting/Script.hpp>

#include <algorithm>

namespace {

// Приоритет рига в эфире: выше любого обычного.
constexpr int kLivePriority = 10;

class CameraZone : public yqlora::Script {
public:
    YQLORA_SCRIPT(CameraZone)

    yqlora::NodeRef rig;
    yqlora::NodeRef fallback;
    yqlora::NodeRef camera;
    int bodyLayers = 0;

    YQLORA_FIELDS(
        field("rig", &CameraZone::rig).tooltip("The camera rig while the player is inside"),
        field("fallback", &CameraZone::fallback).tooltip("The camera rig after the player leaves"),
        field("camera", &CameraZone::camera).tooltip("The camera that hides the player's body in first person"),
        field("bodyLayers", &CameraZone::bodyLayers, yqlora::PropertyHint::Layers)
            .tooltip("Layers of the player's body, not drawn in first person")
    )

protected:
    void onEnable() override
    {
        m_watch.start(*this, [this](yqlora::NodeRef other) {
            if (isPlayer(other)) {
                m_inside = other;
                makeLive(rig);
            }
        });
    }

    void onUpdate(float /*deltaSeconds*/) override
    {
        // Вышел ли игрок: TriggerWatch знает, кто внутри.
        const auto inside = m_watch.inside();
        if (m_inside.id != 0 && std::ranges::find(inside, m_inside) == inside.end()) {
            // Игрок мог сразу войти в другую зону: её риг не перебивается.
            if (isLive(rig)) {
                makeLive(fallback);
            }
            m_inside = {};
        }
    }

    void onDisable() override
    {
        m_watch.stop();
    }

private:
    bool isPlayer(yqlora::NodeRef other) const
    {
        const yqlora::Node* node = scene().find(other);

        return node && node->isInGroup("player");
    }

    bool isLive(yqlora::NodeRef which) const
    {
        auto* cameras = scene().system<yqlora::CameraSystem>();
        if (!cameras) {
            return false;
        }
        const auto rigs = cameras->rigs();

        return std::ranges::any_of(rigs, [&](const yqlora::CameraRig* each) {
            return each->owner()->id() == which.id && each->priority() == kLivePriority;
        });
    }

    void makeLive(yqlora::NodeRef live)
    {
        // Риги разных типов: components<> ищет ровно тип, CameraSystem знает все.
        auto* cameras = scene().system<yqlora::CameraSystem>();
        if (!cameras) {
            return;
        }
        bool firstPerson = false;
        for (yqlora::CameraRig* each : cameras->rigs()) {
            const bool chosen = each->owner()->id() == live.id;
            each->setPriority(chosen ? kLivePriority : 0);
            if (auto* look = dynamic_cast<yqlora::LookCamera*>(each)) {
                look->setInputEnabled(chosen);
            }
            firstPerson = firstPerson || (chosen && dynamic_cast<yqlora::FirstPersonCamera*>(each));
        }
        const yqlora::Node* player = scene().find(m_inside);
        if (auto* interactor = player ? player->getComponent<yqlora::Interactor>() : nullptr) {
            interactor->setMode(firstPerson ? yqlora::InteractMode::Look : yqlora::InteractMode::Ahead);
        }
        if (auto* view = dynamic_cast<yqlora::Camera3D*>(scene().find(camera))) {
            const auto body = static_cast<yqlora::LayerMask>(bodyLayers);
            view->setCullingMask(firstPerson ? view->cullingMask() & ~body : view->cullingMask() | body);
        }
    }

    yqlora::TriggerWatch m_watch;
    yqlora::NodeRef m_inside;
};

YQLORA_REGISTER_SCRIPT(CameraZone).requiresNode<yqlora::Node3D>();

} // namespace
