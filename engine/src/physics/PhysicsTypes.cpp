#include "yqlora/physics/PhysicsTypes.hpp"

#include "yqlora/physics/BoxCollider.hpp"
#include "yqlora/physics/CapsuleCollider.hpp"
#include "yqlora/physics/CharacterController.hpp"
#include "yqlora/physics/Cloth.hpp"
#include "yqlora/physics/ConvexCollider.hpp"
#include "yqlora/physics/CylinderCollider.hpp"
#include "yqlora/physics/Joint.hpp"
#include "yqlora/physics/MeshCollider.hpp"
#include "yqlora/physics/PhysicsChain.hpp"
#include "yqlora/physics/PhysicsSettings.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/physics/RigidBody.hpp"
#include "yqlora/physics/Rope.hpp"
#include "yqlora/physics/SphereCollider.hpp"
#include "yqlora/physics/Vehicle.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <vector>

namespace yqlora {

void registerPhysicsTypes(TypeRegistry& registry)
{
    const PropertyValue kForceDefault = PropertyStorage<ForceMode>::store(ForceMode::Force);
    registry.registerSystem<PhysicsWorld>();

    registry.registerComponent<RigidBody>()
        .category(std::string(categories::kPhysics))
        .guide(std::string(guides::kPhysics))
        .requiresNode<Node3D>()
        .property("motion", &RigidBody::motion, &RigidBody::setMotion)
        .property("mass", &RigidBody::mass, &RigidBody::setMass)
        .min(kMinBodyMass)
        .property("linearDamping", &RigidBody::linearDamping, &RigidBody::setLinearDamping)
        .min(0.0f)
        .property("angularDamping", &RigidBody::angularDamping, &RigidBody::setAngularDamping)
        .min(0.0f)
        .property("gravityScale", &RigidBody::gravityScale, &RigidBody::setGravityScale)
        .property("interpolation", &RigidBody::interpolation, &RigidBody::setInterpolation)
        .property("continuousCollision", &RigidBody::continuousCollision, &RigidBody::setContinuousCollision)
        .property("lockPosition", &RigidBody::lockPosition, &RigidBody::setLockPosition)
        .property("lockRotation", &RigidBody::lockRotation, &RigidBody::setLockRotation)
        .property("startAsleep", &RigidBody::startAsleep, &RigidBody::setStartAsleep)
        .method("velocity", &RigidBody::velocity)
        .method("setVelocity", &RigidBody::setVelocity, {{"velocity"}})
        .method("angularVelocity", &RigidBody::angularVelocity)
        .method("setAngularVelocity", &RigidBody::setAngularVelocity, {{"velocity"}})
        .method("addForce", &RigidBody::addForce, {{"force"}, {"mode", kForceDefault}})
        .method("addForceAtPoint", &RigidBody::addForceAtPoint, {{"force"}, {"point"}, {"mode", kForceDefault}})
        .method("addTorque", &RigidBody::addTorque, {{"torque"}, {"mode", kForceDefault}})
        .method("moveTo", &RigidBody::moveTo, {{"position"}})
        .method("sleep", &RigidBody::sleep)
        .method("wakeUp", &RigidBody::wakeUp)
        .method("isSleeping", &RigidBody::isSleeping)
        .event("onCollisionEnter", &RigidBody::onCollisionEnter, {"collision"})
        .event("onCollisionStay", &RigidBody::onCollisionStay, {"collision"})
        .event("onCollisionExit", &RigidBody::onCollisionExit, {"collision"});

    // Несколько коллайдеров на узле складываются в одно тело.
    registry.registerComponent<Collider>()
        .category(std::string(categories::kColliders))
        .guide(std::string(guides::kPhysics))
        .requiresNode<Node3D>()
        .allowMultiple()
        .property("center", &Collider::center, &Collider::setCenter)
        .property("rotation", &Collider::rotationDegrees, &Collider::setRotationDegrees, PropertyHint::Angle)
        .property("material", &Collider::material, &Collider::setMaterial)
        .property("isTrigger", &Collider::isTrigger, &Collider::setTrigger)
        .property("detectStatic", &Collider::detectStatic, &Collider::setDetectStatic)
        .event("onTriggerEnter", &Collider::onTriggerEnter, {"other"})
        .event("onTriggerExit", &Collider::onTriggerExit, {"other"});
    registry.registerComponent<BoxCollider>()
        .property("size", &BoxCollider::size, &BoxCollider::setSize)
        .min(kMinColliderSize);
    registry.registerComponent<SphereCollider>()
        .property("radius", &SphereCollider::radius, &SphereCollider::setRadius)
        .min(kMinColliderSize);
    registry.registerComponent<CapsuleCollider>()
        .property("radius", &CapsuleCollider::radius, &CapsuleCollider::setRadius)
        .min(kMinColliderSize)
        .property("height", &CapsuleCollider::height, &CapsuleCollider::setHeight)
        .min(kMinColliderSize);
    registry.registerComponent<ConvexCollider>()
        .property("source", &ConvexCollider::source, &ConvexCollider::setSource)
        .property("mesh", &ConvexCollider::mesh, &ConvexCollider::setMesh)
        .resource(MeshData::kResourceKind)
        .shownWhen("source", {"Mesh"});
    registry.registerComponent<MeshCollider>()
        .property("source", &MeshCollider::source, &MeshCollider::setSource)
        .property("mesh", &MeshCollider::mesh, &MeshCollider::setMesh)
        .resource(MeshData::kResourceKind)
        .shownWhen("source", {"Mesh"});
    registry.registerComponent<CylinderCollider>()
        .property("radius", &CylinderCollider::radius, &CylinderCollider::setRadius)
        .min(kMinColliderSize)
        .property("height", &CylinderCollider::height, &CylinderCollider::setHeight)
        .min(kMinColliderSize);

    registry.registerComponent<CharacterController>()
        .category(std::string(categories::kPhysics))
        .guide(std::string(guides::kPhysics))
        .requiresNode<Node3D>()
        .property("radius", &CharacterController::radius, &CharacterController::setRadius)
        .min(kMinCharacterSize)
        .property("height", &CharacterController::height, &CharacterController::setHeight)
        .min(kMinCharacterSize)
        .property("center", &CharacterController::center, &CharacterController::setCenter)
        .property(
            "slopeLimit",
            &CharacterController::slopeLimit,
            &CharacterController::setSlopeLimit,
            PropertyHint::Angle
        )
        .range(0.0f, kMaxCharacterSlope)
        .property("stepHeight", &CharacterController::stepHeight, &CharacterController::setStepHeight)
        .min(0.0f)
        .property("walkStairs", &CharacterController::walkStairs, &CharacterController::setWalkStairs)
        .property("stickToGround", &CharacterController::stickToGround, &CharacterController::setStickToGround)
        .property("stickDistance", &CharacterController::stickDistance, &CharacterController::setStickDistance)
        .min(0.0f)
        .property("slopeSpeed", &CharacterController::slopeSpeed, &CharacterController::setSlopeSpeed)
        .property("skinWidth", &CharacterController::skinWidth, &CharacterController::setSkinWidth)
        .min(0.0f)
        .property("mass", &CharacterController::mass, &CharacterController::setMass)
        .min(kMinCharacterSize)
        .property("pushForce", &CharacterController::pushForce, &CharacterController::setPushForce)
        .min(0.0f)
        .method("move", &CharacterController::move, {{"velocity"}, {"deltaSeconds"}})
        .method("isGrounded", &CharacterController::isGrounded)
        .method("groundNormal", &CharacterController::groundNormal)
        .method("groundVelocity", &CharacterController::groundVelocity)
        .method("velocity", &CharacterController::velocity)
        .method("resize", &CharacterController::resize, {{"height"}})
        .event("onControllerHit", &CharacterController::onControllerHit, {"other"});

    // Звено цепи держит скрепление с предыдущим звеном и со следующим.
    registry.registerComponent<Joint>()
        .category(std::string(categories::kJoints))
        .guide(std::string(guides::kPhysics))
        .requiresComponent<RigidBody>()
        .allowMultiple()
        .property("connectedBody", &Joint::connectedBody, &Joint::setConnectedBody)
        .property("anchor", &Joint::anchor, &Joint::setAnchor)
        .property("collideConnected", &Joint::collideConnected, &Joint::setCollideConnected)
        .property("breakForce", &Joint::breakForce, &Joint::setBreakForce)
        .min(0.0f)
        .property("breakTorque", &Joint::breakTorque, &Joint::setBreakTorque)
        .min(0.0f)
        .property("solverStepsOverride", &Joint::solverStepsOverride, &Joint::setSolverStepsOverride)
        .range(0, kMaxJointSolverSteps)
        .method("force", &Joint::force)
        .method("torque", &Joint::torque)
        .event("onBreak", &Joint::onBreak);
    registry.registerComponent<AxisJoint>()
        .property("axis", &AxisJoint::axis, &AxisJoint::setAxis)
        .property("limits", &AxisJoint::limits, &AxisJoint::setLimits)
        .property("limitSpring", &AxisJoint::limitSpring, &AxisJoint::setLimitSpring)
        .property("motor", &AxisJoint::motor, &AxisJoint::setMotor)
        .property("motorTarget", &AxisJoint::motorTarget, &AxisJoint::setMotorTarget)
        .shownWhen("motor", {"Velocity", "Position"})
        .property("maxMotorForce", &AxisJoint::maxMotorForce, &AxisJoint::setMaxMotorForce)
        .min(0.0f)
        .shownWhen("motor", {"Velocity", "Position"});
    registry.registerComponent<FixedJoint>();
    registry.registerComponent<PointJoint>();
    registry.registerComponent<HingeJoint>().method("angle", &HingeJoint::angle);
    registry.registerComponent<SliderJoint>().method("position", &SliderJoint::position);
    registry.registerComponent<DistanceJoint>()
        .property("connectedAnchor", &DistanceJoint::connectedAnchor, &DistanceJoint::setConnectedAnchor)
        .property("minDistance", &DistanceJoint::minDistance, &DistanceJoint::setMinDistance)
        .property("maxDistance", &DistanceJoint::maxDistance, &DistanceJoint::setMaxDistance)
        .property("spring", &DistanceJoint::spring, &DistanceJoint::setSpring);
    registry.registerComponent<ConeJoint>()
        .property("axis", &ConeJoint::axis, &ConeJoint::setAxis)
        .property("halfConeAngle", &ConeJoint::halfConeAngle, &ConeJoint::setHalfConeAngle, PropertyHint::Angle)
        .range(0.0f, kMaxJointHalfAngle);
    registry.registerComponent<SwingTwistJoint>()
        .property("axis", &SwingTwistJoint::axis, &SwingTwistJoint::setAxis)
        .property(
            "normalHalfConeAngle",
            &SwingTwistJoint::normalHalfConeAngle,
            &SwingTwistJoint::setNormalHalfConeAngle,
            PropertyHint::Angle
        )
        .range(0.0f, kMaxJointHalfAngle)
        .property(
            "planeHalfConeAngle",
            &SwingTwistJoint::planeHalfConeAngle,
            &SwingTwistJoint::setPlaneHalfConeAngle,
            PropertyHint::Angle
        )
        .range(0.0f, kMaxJointHalfAngle)
        .property("twistMin", &SwingTwistJoint::twistMin, &SwingTwistJoint::setTwistMin, PropertyHint::Angle)
        .range(-kMaxJointHalfAngle, 0.0f)
        .property("twistMax", &SwingTwistJoint::twistMax, &SwingTwistJoint::setTwistMax, PropertyHint::Angle)
        .range(0.0f, kMaxJointHalfAngle)
        .property("maxFrictionTorque", &SwingTwistJoint::maxFrictionTorque, &SwingTwistJoint::setMaxFrictionTorque)
        .min(0.0f)
        .property("motor", &SwingTwistJoint::motor, &SwingTwistJoint::setMotor)
        .property("motorTarget", &SwingTwistJoint::motorTarget, &SwingTwistJoint::setMotorTarget)
        .shownWhen("motor", {"Velocity", "Position"})
        .property("maxMotorTorque", &SwingTwistJoint::maxMotorTorque, &SwingTwistJoint::setMaxMotorTorque)
        .min(0.0f)
        .shownWhen("motor", {"Velocity", "Position"});
    registry.registerComponent<SixDofJoint>()
        .property("lockLinear", &SixDofJoint::lockLinear, &SixDofJoint::setLockLinear)
        .property("lockAngular", &SixDofJoint::lockAngular, &SixDofJoint::setLockAngular)
        .property("linearX", &SixDofJoint::linearX, &SixDofJoint::setLinearX)
        .property("linearY", &SixDofJoint::linearY, &SixDofJoint::setLinearY)
        .property("linearZ", &SixDofJoint::linearZ, &SixDofJoint::setLinearZ)
        .property("angularX", &SixDofJoint::angularX, &SixDofJoint::setAngularX)
        .property("angularY", &SixDofJoint::angularY, &SixDofJoint::setAngularY)
        .property("angularZ", &SixDofJoint::angularZ, &SixDofJoint::setAngularZ)
        .property("linearSpring", &SixDofJoint::linearSpring, &SixDofJoint::setLinearSpring);

    registry.registerComponent<PhysicsChain>()
        .category(std::string(categories::kPhysics))
        .guide(std::string(guides::kPhysics))
        .requiresNode<Node3D>()
        .property("segments", &PhysicsChain::segments, &PhysicsChain::setSegments)
        .range(kMinChainSegments, kMaxChainSegments)
        .property("length", &PhysicsChain::length, &PhysicsChain::setLength)
        .min(kMinChainSize)
        .property("radius", &PhysicsChain::radius, &PhysicsChain::setRadius)
        .min(kMinChainSize)
        .property("mass", &PhysicsChain::mass, &PhysicsChain::setMass)
        .min(kMinChainSize)
        .property("bendLimit", &PhysicsChain::bendLimit, &PhysicsChain::setBendLimit, PropertyHint::Angle)
        .range(0.0f, kMaxChainBendDegrees)
        .property("twistLimit", &PhysicsChain::twistLimit, &PhysicsChain::setTwistLimit, PropertyHint::Angle)
        .range(0.0f, kMaxChainBendDegrees)
        .property("stiffness", &PhysicsChain::stiffness, &PhysicsChain::setStiffness)
        .min(0.0f)
        .property("damping", &PhysicsChain::damping, &PhysicsChain::setDamping)
        .min(0.0f)
        .property("maxTorque", &PhysicsChain::maxTorque, &PhysicsChain::setMaxTorque)
        .min(0.0f)
        .property("sideGrip", &PhysicsChain::sideGrip, &PhysicsChain::setSideGrip)
        .range(0.0f, 1.0f)
        .property("forwardGrip", &PhysicsChain::forwardGrip, &PhysicsChain::setForwardGrip)
        .range(0.0f, 1.0f)
        .property("material", &PhysicsChain::material, &PhysicsChain::setMaterial)
        .method("setBend", &PhysicsChain::setBend, {{"index"}, {"side"}, {"up"}})
        .method("setBends", &PhysicsChain::setBends, {{"bends"}})
        .method("targetBend", &PhysicsChain::targetBend, {{"index"}})
        .method("bend", &PhysicsChain::bend, {{"index"}})
        .method("linkPosition", &PhysicsChain::linkPosition, {{"index"}})
        .method("linkVelocity", &PhysicsChain::linkVelocity, {{"index"}})
        .method("relax", &PhysicsChain::relax)
        .method("relaxed", &PhysicsChain::relaxed)
        .event("onCollisionEnter", &PhysicsChain::onCollisionEnter, {"collision"})
        .event("onCollisionStay", &PhysicsChain::onCollisionStay, {"collision"})
        .event("onCollisionExit", &PhysicsChain::onCollisionExit, {"collision"});

    registry.registerComponent<SoftBody>()
        .category(std::string(categories::kPhysics))
        .guide(std::string(guides::kCloth))
        .requiresNode<Node3D>()
        .requiresComponent<MeshRenderer>()
        .property("stretchStiffness", &SoftBody::stretchStiffness, &SoftBody::setStretchStiffness)
        .range(0.0f, 1.0f)
        .property("bendStiffness", &SoftBody::bendStiffness, &SoftBody::setBendStiffness)
        .range(0.0f, 1.0f)
        .property("damping", &SoftBody::damping, &SoftBody::setDamping)
        .min(0.0f)
        .property("material", &SoftBody::material, &SoftBody::setMaterial)
        .property("iterations", &SoftBody::iterations, &SoftBody::setIterations)
        .range(kMinSoftBodyIterations, kMaxSoftBodyIterations)
        .property("dragCoefficient", &SoftBody::dragCoefficient, &SoftBody::setDragCoefficient)
        .min(0.0f)
        .property("liftCoefficient", &SoftBody::liftCoefficient, &SoftBody::setLiftCoefficient)
        .min(0.0f)
        .property("windInfluence", &SoftBody::windInfluence, &SoftBody::setWindInfluence)
        .min(0.0f)
        .property("reducedIterations", &SoftBody::reducedIterations, &SoftBody::setReducedIterations)
        .range(kMinSoftBodyIterations, kMaxSoftBodyIterations)
        .property("simulateDistance", &SoftBody::simulateDistance, &SoftBody::setSimulateDistance)
        .min(0.0f)
        .property("reducedDistance", &SoftBody::reducedDistance, &SoftBody::setReducedDistance)
        .min(0.0f)
        .property("maxVertices", &SoftBody::maxVertices, &SoftBody::setMaxVertices)
        .min(0.0f)
        .property("collisionLayers", &SoftBody::collisionLayers, &SoftBody::setCollisionLayers, PropertyHint::Layers)
        .property("collideWithCharacters", &SoftBody::collideWithCharacters, &SoftBody::setCollideWithCharacters)
        .method("addImpulse", &SoftBody::addImpulse, {{"position"}, {"impulse"}, {"radius"}})
        .method("teleport", &SoftBody::teleport)
        .method("frozen", &SoftBody::frozen)
        .method("activeIterations", &SoftBody::activeIterations)
        .method("vertexCount", &SoftBody::vertexCount)
        .method("vertexPosition", &SoftBody::vertexPosition, {{"vertex"}});
    registry.registerComponent<Cloth>()
        .property("shearStiffness", &Cloth::shearStiffness, &Cloth::setShearStiffness)
        .range(0.0f, 1.0f)
        .property("massPerArea", &Cloth::massPerArea, &Cloth::setMassPerArea)
        .min(kMinSoftBodyMass)
        .property("thickness", &Cloth::thickness, &Cloth::setThickness)
        .min(0.0f)
        .property("simMesh", &Cloth::simMesh, &Cloth::setSimMesh)
        .resource(MeshData::kResourceKind)
        .property("pinDistance", &Cloth::pinDistance, &Cloth::setPinDistance)
        .min(0.0f)
        // Веса и якоря задаёт кисть закрепления и код, а не поля инспектора.
        .property("pinWeights", &Cloth::pinWeights, &Cloth::setPinWeights)
        .notShown()
        .property("anchors", &Cloth::anchors, &Cloth::setAnchors)
        .notShown()
        .method("pinWeight", &Cloth::pinWeight, {{"vertex"}})
        .method("setPinWeight", &Cloth::setPinWeight, {{"vertex"}, {"weight"}})
        .method("pin", &Cloth::pin, {{"vertex"}, {"node"}})
        .method("unpin", &Cloth::unpin, {{"vertex"}});
    registry.registerComponent<Rope>()
        .property("length", &Rope::length, &Rope::setLength)
        .min(kMinRopeSize)
        .property("segments", &Rope::segments, &Rope::setSegments)
        .range(kMinRopeSegments, kMaxRopeSegments)
        .property("radius", &Rope::radius, &Rope::setRadius)
        .min(kMinRopeSize)
        .property("sides", &Rope::sides, &Rope::setSides)
        .range(kMinRopeSides, kMaxRopeSides)
        .property("massPerLength", &Rope::massPerLength, &Rope::setMassPerLength)
        .min(kMinSoftBodyMass)
        .property("pinStart", &Rope::pinStart, &Rope::setPinStart)
        .property("startNode", &Rope::startNode, &Rope::setStartNode)
        .node<Node3D>()
        .property("pinEnd", &Rope::pinEnd, &Rope::setPinEnd)
        .property("endNode", &Rope::endNode, &Rope::setEndNode)
        .node<Node3D>()
        .property("endPosition", &Rope::endPosition, &Rope::setEndPosition)
        .method("point", &Rope::point, {{"t"}});

    registry.registerComponent<Vehicle>()
        .category(std::string(categories::kPhysics))
        .guide(std::string(guides::kPhysics))
        .requiresNode<Node3D>()
        .requiresComponent<RigidBody>()
        .property("kind", &Vehicle::kind, &Vehicle::setKind)
        .property("maxLeanAngle", &Vehicle::maxLeanAngle, &Vehicle::setMaxLeanAngle, PropertyHint::Angle)
        .range(0.0f, kMaxVehicleLeanAngle)
        .shownWhen("kind", {"Motorcycle"})
        .property("engineTorque", &Vehicle::engineTorque, &Vehicle::setEngineTorque)
        .min(0.0f)
        .property("torqueCurve", &Vehicle::torqueCurve, &Vehicle::setTorqueCurve)
        .property("minRpm", &Vehicle::minRpm, &Vehicle::setMinRpm)
        .min(0.0f)
        .property("maxRpm", &Vehicle::maxRpm, &Vehicle::setMaxRpm)
        .min(0.0f)
        .property("engineInertia", &Vehicle::engineInertia, &Vehicle::setEngineInertia)
        .min(0.0f)
        .property("gearbox", &Vehicle::gearbox, &Vehicle::setGearbox)
        .property("gearRatios", &Vehicle::gearRatios, &Vehicle::setGearRatios)
        .property("reverseRatio", &Vehicle::reverseRatio, &Vehicle::setReverseRatio)
        .property("shiftSeconds", &Vehicle::shiftSeconds, &Vehicle::setShiftSeconds)
        .min(0.0f)
        .property("shiftUpRpm", &Vehicle::shiftUpRpm, &Vehicle::setShiftUpRpm)
        .min(0.0f)
        .shownWhen("gearbox", {"Auto"})
        .property("shiftDownRpm", &Vehicle::shiftDownRpm, &Vehicle::setShiftDownRpm)
        .min(0.0f)
        .shownWhen("gearbox", {"Auto"})
        .property("differentialRatio", &Vehicle::differentialRatio, &Vehicle::setDifferentialRatio)
        .min(0.0f)
        .property("limitedSlipRatio", &Vehicle::limitedSlipRatio, &Vehicle::setLimitedSlipRatio)
        .min(1.0f)
        .property("frontTorqueShare", &Vehicle::frontTorqueShare, &Vehicle::setFrontTorqueShare)
        .range(0.0f, 1.0f)
        .property("antiRollStiffness", &Vehicle::antiRollStiffness, &Vehicle::setAntiRollStiffness)
        .min(0.0f)
        .method("setInput", &Vehicle::setInput, {{"throttle"}, {"brake"}, {"steering"}, {"handbrake"}})
        .method("throttle", &Vehicle::throttle)
        .method("brake", &Vehicle::brake)
        .method("steering", &Vehicle::steering)
        .method("handbrake", &Vehicle::handbrake)
        .method("speed", &Vehicle::speed)
        .method("rpm", &Vehicle::rpm)
        .method("gear", &Vehicle::gear)
        .method("shiftTo", &Vehicle::shiftTo, {{"gear"}})
        .method("isTipped", &Vehicle::isTipped)
        .method("recover", &Vehicle::recover)
        .method("wheelCount", &Vehicle::wheelCount)
        .method("wheel", &Vehicle::wheel, {{"index"}})
        .event("onGearChanged", &Vehicle::onGearChanged, {"gear"})
        .event("onWheelContact", &Vehicle::onWheelContact, {"wheel", "grounded"});

    registry.registerComponent<VehicleWheel>()
        .category(std::string(categories::kPhysics))
        .guide(std::string(guides::kPhysics))
        .requiresNode<Node3D>()
        .property("radius", &VehicleWheel::radius, &VehicleWheel::setRadius)
        .min(0.0f)
        .property("width", &VehicleWheel::width, &VehicleWheel::setWidth)
        .min(0.0f)
        .property("suspensionTravel", &VehicleWheel::suspensionTravel, &VehicleWheel::setSuspensionTravel)
        .min(0.0f)
        .property("suspensionFrequency", &VehicleWheel::suspensionFrequency, &VehicleWheel::setSuspensionFrequency)
        .min(0.0f)
        .property("suspensionDamping", &VehicleWheel::suspensionDamping, &VehicleWheel::setSuspensionDamping)
        .min(0.0f)
        .property("maxSteerAngle", &VehicleWheel::maxSteerAngle, &VehicleWheel::setMaxSteerAngle, PropertyHint::Angle)
        .range(0.0f, kMaxVehicleSteerAngle)
        .property("maxBrakeTorque", &VehicleWheel::maxBrakeTorque, &VehicleWheel::setMaxBrakeTorque)
        .min(0.0f)
        .property("maxHandbrakeTorque", &VehicleWheel::maxHandbrakeTorque, &VehicleWheel::setMaxHandbrakeTorque)
        .min(0.0f)
        .property("driven", &VehicleWheel::driven, &VehicleWheel::setDriven)
        .property("longitudinalGrip", &VehicleWheel::longitudinalGrip, &VehicleWheel::setLongitudinalGrip)
        .property("lateralGrip", &VehicleWheel::lateralGrip, &VehicleWheel::setLateralGrip)
        .method("isGrounded", &VehicleWheel::isGrounded)
        .method("longitudinalSlip", &VehicleWheel::longitudinalSlip)
        .method("lateralSlip", &VehicleWheel::lateralSlip)
        .method("suspensionLength", &VehicleWheel::suspensionLength)
        .method("steerAngle", &VehicleWheel::steerAngle)
        .method("contactPoint", &VehicleWheel::contactPoint)
        .method("contactNode", &VehicleWheel::contactNode)
        .method("surface", &VehicleWheel::surface);

    registry.registerSettings<PhysicsSettings>("physics")
        .property("gravity", &PhysicsSettings::gravity, &PhysicsSettings::setGravity)
        .property("velocitySteps", &PhysicsSettings::velocitySteps, &PhysicsSettings::setVelocitySteps)
        .range(kMinSolverSteps, kMaxSolverSteps)
        .property("positionSteps", &PhysicsSettings::positionSteps, &PhysicsSettings::setPositionSteps)
        .range(kMinSolverSteps, kMaxSolverSteps)
        .property("defaultMaterial", &PhysicsSettings::defaultMaterial, &PhysicsSettings::setDefaultMaterial)
        .property("airDensity", &PhysicsSettings::airDensity, &PhysicsSettings::setAirDensity)
        .min(0.0f)
        .property("clothBudget", &PhysicsSettings::clothBudget, &PhysicsSettings::setClothBudget)
        .min(0.0f)
        // В файле - пары слоёв, которые не сталкиваются; в окне - таблица.
        .property(
            "ignoredCollisions",
            [](const PhysicsSettings& settings) {
                return settings.collisions().ignoredPairs();
            },
            [](PhysicsSettings& settings, const std::vector<LayerPair>& pairs) {
                settings.collisions().setIgnoredPairs(pairs);
            },
            PropertyHint::CollisionMatrix
        );
}

} // namespace yqlora
