# Vehicles

[Русская версия](vehicles.ru.md)

Cars, trucks, motorcycles and tracked vehicles driven by physics: wheels
with suspension and tyre grip, an engine with gears, steering and brakes.

Status marks: see [README](README.md).

## Decisions [planned]

- **Jolt's vehicles, not our own.** Jolt has `VehicleConstraint` with
  wheeled (cars, motorcycles with leaning) and tracked controllers:
  suspension, tyre friction by slip, an engine torque curve, a gearbox,
  differentials, anti-roll bars. The engine wraps them in components the
  same way it wraps bodies and joints.
- **Components on the body's node**: `Vehicle` (requires `RigidBody`; the
  kind `Wheeled`, `Motorcycle` or `Tracked`, the engine: max torque, a
  torque curve over RPM, min and max RPM, inertia; the gearbox: `Auto` or
  `Manual`, gear ratios, shift times and RPMs; differentials and the
  share of torque front and rear; anti-roll bars) and `VehicleWheel` on
  child nodes (the wheel is where its node is: radius, width, suspension
  length, stiffness as a frequency and damping, max steering angle, max
  brake and handbrake torque, which axle it drives, the tyre grip curves).
  The wheel's node is turned and rolled by the vehicle, so a wheel model
  under it just follows.
- **Input is separate**: `Vehicle` takes `throttle`, `brake`, `steering`,
  `handbrake` (-1..1, 0..1) from code; the ready `VehicleController`
  reads them from input actions (`Throttle`, `Brake`, `Steer`,
  `Handbrake`, default bindings for keys and a gamepad), steers less at
  speed and brakes when the throttle is reversed, so a car drives without
  a script.
- **What a game needs to react**: speed, RPM, gear, each wheel's contact,
  surface (the physics material under it), slip and suspension length;
  events `onGearChanged`, `onWheelContact`. Engine sounds by RPM, skid
  sounds, dust particles and skid mark decals are made by the game from
  these values.
- **Getting in and out** uses the ready `Interactable` and input contexts:
  a context of the vehicle replaces the player's while driving; the camera
  is a `FollowCamera` or `ThirdPersonCamera` rig.
- **Debugging**: a debug channel draws wheels, suspension rays, contact
  points and slip.

## Where the engine ends and the game begins

The engine simulates vehicles and gives their values and the ready
controller. How a car sounds, which cars a game has and how they feel
(arcade or simulation is a matter of the values) is the game.

## From code

- `Vehicle`: `setInput(throttle, brake, steering, handbrake)`, `speed()`,
  `rpm()`, `gear()`, `shiftTo(gear)`, `wheel(i)` with contact, slip,
  surface; every property.
- `VehicleWheel`: every property, `isGrounded()`, `slip()`.

## Phases (a commit per phase)

### VH.1 Wheeled vehicles

- `Vehicle` and `VehicleWheel` over Jolt's `WheeledVehicleController`,
  the engine curve, the gearbox, differentials, anti-roll bars, wheel
  nodes turned and rolled.
- Tests: a car on a plane with throttle speeds up and shifts up at its
  RPM; brakes stop it within the distance its torque gives; steering
  turns it; at rest on a slope the handbrake holds it; a wheel off the
  ground reports no contact.

### VH.2 Motorcycles, tracked vehicles and surfaces

- The motorcycle kind with leaning, the tracked kind, tyre grip by the
  physics material under a wheel, the values of each wheel.
- Tests: a motorcycle stays up while moving and leans into a turn; a
  tracked vehicle turns in place; the same car stops longer on ice than on
  asphalt.
- Sinking into mud and snow and the ruts come later with soft ground,
  see [terrain](terrain.md#soft-ground-mud-and-snow).

### VH.3 The controller, the editor and debugging

- `VehicleController`, the default actions, the debug channel, the wheel
  gizmo, "Create > Vehicle" (a body with four wheels), getting in and out
  in the guide's scene.
- Tests: the controller drives the car from simulated actions; reversing
  the throttle at speed brakes first, then reverses.

### VH.4 Documents

This file (marks [done]), physics (vehicles), input (the actions), the
guide "A car you can drive", README.
