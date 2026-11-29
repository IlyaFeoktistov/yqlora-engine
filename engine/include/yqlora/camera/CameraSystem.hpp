#pragma once

#include "yqlora/camera/CameraPose.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace yqlora {

class CameraDirector;
class CameraRig;
class Node3D;

// Риги и режиссёры камер сцены. В lateUpdate, после onLateUpdate
// компонентов (цели уже сдвинуты, тела физики сглажены), сначала шагают
// риги и ставят свои узлы, затем режиссёры ставят свои камеры.
class YQLORA_API CameraSystem final : public SceneSystem {
public:
    YQLORA_TYPE(CameraSystem, SceneSystem)

    explicit CameraSystem(Scene& scene);
    ~CameraSystem() override;

    void lateUpdate(float deltaSeconds) override;

    void add(CameraRig& rig);
    void remove(const CameraRig& rig);
    void add(CameraDirector& director);
    void remove(const CameraDirector& director);

    // Номер очередного включения рига: позже включённый - больший.
    std::uint64_t nextEnableOrder()
    {
        return ++m_enables;
    }

    std::span<CameraRig* const> rigs() const
    {
        return m_rigs;
    }

private:
    std::vector<CameraRig*> m_rigs;
    std::vector<CameraDirector*> m_directors;
    std::uint64_t m_enables = 0;
};

// Поза узла камеры: положение и поворот без масштаба и угол обзора, если
// узел - Camera3D (иначе 0).
YQLORA_API CameraPose cameraPoseOf(const Node3D& node);

// Ставит узел в позу: масштаб узла остаётся; угол обзора - у Camera3D и
// только заданный (не 0).
YQLORA_API void placeCamera(Node3D& node, const CameraPose& pose);

} // namespace yqlora
