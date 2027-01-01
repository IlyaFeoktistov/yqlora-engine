# Vehicles

[Русская версия](vehicles.ru.md)

Cars, trucks, motorcycles and tracked vehicles driven by physics: wheels
with suspension and tyre grip, an engine with gears, steering and brakes.
Boats and sailing ships on [water](water.md): they float on the waves, are
pushed by a propeller or by the wind in their sails and steered by a rudder.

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
- **Damage: dents, loose parts, broken glass.** A `VehicleDamage` next
  to `Vehicle` turns hits into visible and felt damage, all from physics
  contacts, without game code:
  - **Dents.** Every mesh under the vehicle's node is bent by one
    deformation cage: a grid of points over the vehicle's bounds (about
    half a metre apart) that each keep a displacement. A contact whose
    impulse is above `dentThreshold` pushes the cage points near it along
    the impulse, by the impulse over `stiffness`, fading over
    `dentRadius`, never deeper than `maxDent`; the vertices take the
    displacement of the cage around them (trilinear), the normals are
    computed again, so the dent is lit right. Work is done only on a hit
    and only in the touched part of the cage, on a worker thread, and the
    meshes are uploaded as runtime meshes. Because the cage, not the
    triangles, is bent, any model (a low or a detailed body, several
    submeshes, the parts below) dents the same way and a seam between
    parts does not open. The collider follows the cage too (the hull is
    built again from the bent points), so a crushed bonnet is shorter for
    physics as well.
  - **Parts.** Child nodes marked `VehiclePart` (bumpers, doors,
    bonnet, boot, mirrors, wheels) have `health`; hits take it by their
    impulse near the part. Below `looseAt` a part hangs on a hinge joint
    (a door swings, a bumper drags at one end), at zero it falls off as a
    body of its own with its mesh and collider, the dents it had kept.
  - **Glass.** A part of the kind `Glass` breaks at its threshold: its
    material changes to the cracked one, a second hit removes it and
    emits the shards effect.
  - **What it changes in driving**: a damaged wheel gets a camber and
    pulls the car aside, a hit engine (`engineHealth`) loses torque and
    smokes below a share; `onDamaged(part, impulse, point)` and
    `onPartLost(part)` let a game add sounds, a fire or a score.
  - **Repair**: `repair()` puts the cage back to zero, the parts back on
    their nodes and the glass back, at once or over a time.

- **Boats float, the boat pushes.** Floating and waves are
  [water's](water.md) `WaterBody`; a `Boat` next to `RigidBody` adds what
  moves a hull through water:
  - **Thrust**: child nodes `BoatThruster` (a propeller or an outboard
    motor) push along their axis by `throttle` times `maxThrust`, only
    while the node is under the water surface (`waterHeightAt`), so a
    propeller lifted by a wave spins in the air without pushing.
  - **The keel**: water resists a hull sideways far more than forwards;
    `Boat` applies drag along its three axes (`dragForward`, `dragSide`,
    `dragVertical`, by the square of the speed through water, the current
    subtracted), so a boat goes where its bow points and drifts only a
    little in a turn.
  - **The rudder**: a child node `BoatRudder` turned by `steering` up to
    `maxAngle` gives a side force by the square of the speed through water
    at its point, so a boat steers only while moving, as a real one does,
    and a thruster may be turned with it (an outboard motor).
  - **Sails**: a `Sail` on a child node takes the wind of
    [wind](wind.md) at its point minus the boat's velocity (the apparent
    wind) and turns it into a force by the angle of attack between the
    wind and the sail (lift and drag curves of a sail, area, `trim` - the
    angle the sheet lets the sail out to, `reef` - the raised share); the
    force is applied to the hull at the sail's node, so a ship heels in a
    strong wind and the keel turns the side push into going forward.
    Sailing close to the wind, a run and being in irons come from the same
    curves. The sail's look is a [cloth](cloth.md) on the same node: it
    fills and flaps in the same wind, pinned to the yard and the mast, but
    the force is computed from the sail's shape, so driving does not depend
    on the cloth settling.
- **Boat input**: `Boat` takes `throttle`, `steering` and, per sail,
  `trim` and `reef` from code; the ready `BoatController` reads the actions
  `Throttle`, `Steer`, `SailTrim`, `SailReef`, so a boat or a ship sails
  without a script; getting on board is the same `Interactable` and input
  context as for a car.

## Where the engine ends and the game begins

The engine simulates vehicles and gives their values and the ready
controller. How a car sounds, which cars a game has and how they feel
(arcade or simulation is a matter of the values) is the game.

## From code

- `Vehicle`: `setInput(throttle, brake, steering, handbrake)`, `speed()`,
  `rpm()`, `gear()`, `shiftTo(gear)`, `wheel(i)` with contact, slip,
  surface; every property.
- `VehicleWheel`: every property, `isGrounded()`, `slip()`.
- `Boat`: `setInput(throttle, steering)`, `speedThroughWater()`,
  `isFloating()`; `BoatThruster`, `BoatRudder`: every property,
  `isSubmerged()`; `Sail`: `setTrim`, `setReef`, `apparentWind()`,
  `force()`; every property.

## Phases (a commit per phase)

### VH.1 Wheeled vehicles [done]

- `Vehicle` and `VehicleWheel` over Jolt's `WheeledVehicleController`,
  the engine curve, the gearbox, differentials, anti-roll bars, wheel
  nodes turned and rolled. Axles come from the wheels' positions along the
  car (closer than `kVehicleAxleTolerance`), a wheel with a negative X is
  left; the suspension is attached above the wheel's node by its length at
  rest under the car's weight, so a standing car keeps its wheels where
  their nodes were. Tyre grip follows the physics material under a wheel
  already here: the grip curves are for the default friction (0.6), another
  material scales them by its friction over it.
- Tests: a car on a plane with throttle speeds up and shifts up at its
  RPM; brakes stop it within the distance its torque gives; steering
  turns it; at rest on a slope the handbrake holds it; a wheel off the
  ground reports no contact.

### VH.2 Motorcycles, tracked vehicles and surfaces [done]

- The motorcycle kind with leaning, the tracked kind, the surface of each
  wheel in its values. A motorcycle rolls on rounded wheels and its lean
  spring is set from the body's inertia about the axis of travel, so a
  light and a heavy bike balance alike. The wheels on the left and on the
  right of a tracked vehicle are its two tracks; the driven wheel of a
  track is its first `driven` wheel or else the rearmost; a track grips
  along by the peak of the wheel's grip curve and across by half of it;
  steering without throttle turns it in place, at speed the inner track
  goes slower.
- Tests: a motorcycle stays up while moving and leans into a turn; a
  tracked vehicle turns in place; the same car stops longer on ice than on
  asphalt.
- Sinking into mud and snow and the ruts come later with soft ground,
  see [terrain](terrain.md#soft-ground-mud-and-snow).

### VH.3 The controller, the editor and debugging [done]

- `VehicleController`, the default actions, the debug channel, the wheel
  gizmo, "Create > Vehicle" (presets: a car, a truck, a motorcycle, a tank),
  getting in and out in the guide's scene (with VH.6 and VH.7). The actions
  `Throttle`, `Brake`, `Steer` and `Handbrake` are in the group `Vehicle`:
  the brake pedal brakes at speed and drives backwards almost at a stop
  (`vehiclePedals`), the steering eases in at `steerRate` and weakens to
  `highSpeedSteer` at `highSpeed`.
- Tests: the controller drives the car from simulated actions; reversing
  the throttle at speed brakes first, then reverses.

### VH.4 Damage

- `VehicleDamage` with the deformation cage, dents on a worker thread,
  the collider from the bent cage, `VehiclePart` with loosening and
  falling off, glass, the effect on wheels and the engine, events,
  `repair()`; the damage settings in the inspector and a "Hit here" test
  in the editor.
- Tests: a hit below the threshold leaves no dent; a hit above it moves
  the vertices near the point along the impulse and not those a metre
  away; a stronger hit dents deeper, never past `maxDent`; two touching
  parts dent without a gap between them; a part loses health by its hits,
  hangs at `looseAt` and falls off at zero as a body; a broken wheel pulls
  the car aside; `repair()` gives back the original vertices exactly; a
  dent costs no frame time on the main thread beyond the upload.

### Water (WT.1 to WT.4)

After VH.4 the phases WT.1 to WT.4 of [water](water.md): water bodies and
floating, waves the same on the GPU and in code, the pond by spline and
the sea to the horizon with a shore, the `Water` shader template and being
under water.

### VH.5 Boats and sailing ships

- `Boat`, `BoatThruster`, `BoatRudder`, `Sail` (the apparent wind, lift
  and drag curves, trim and reef, the force at the sail's node, a cloth on
  the same node for the look), `BoatController` with its actions, "Create >
  Boat" (a hull with a motor and a rudder) and "Create > Sailing ship" (a
  hull, a mast with a cloth sail, a rudder), a debug channel with the
  forces.
- Tests: a boat at full throttle reaches the speed where thrust equals
  drag and goes straight; a thruster above the water pushes nothing; the
  rudder turns a moving boat and does nothing to a standing one; with the
  wind from the side and the sail trimmed half out a ship goes forward and
  heels, with the wind from the bow it stops (in irons); a reefed sail
  pushes less; the boat rises and falls with a wave, at 20 to 240 frames a
  second alike.

### VH.6a The corner of the showcase: land [done]

Made right after VH.3, before the water: the land needs nothing of it, and
dents join the cars by themselves with VH.4.

- A car at the player's spawn to get in and drive at once; next to it a
  test ground: ramps, bumps, potholes and a washboard, where the travel
  of the springs, the rebound and the roll show; a race track along a
  spline road with a start, a finish and lap times; a car, a truck, a
  motorcycle and a tank to pick at the ground; cars at the village and
  at the far quarters to drive along the roads to any stand, dents and
  all.
- Getting in and out is a script of the showcase (`DriverSeat`): the
  vehicle's `Interactable` seats the player, a vehicle input context lets
  driving through, a camera rig follows the car; the lap time is the
  script `LapTimer` on the start line.

### VH.6b The corner of the showcase: the sea

- The sea past the shore of the showcase world: big waves, a sailing
  ship at a pier to steer (the helm, the sails, rocking on the waves), a
  motor boat; signs with hints, as in every corner.

### VH.7 Documents

This file (marks [done]), [water](water.md) (WT.5), physics (vehicles,
buoyancy), input (the actions), materials (the water template), the
guides "A car you can drive" (with a crash) and "A lake with a boat" (a
pond, the sea with surf, a sailing ship), README.
