# Portals

[Русская версия](portals.ru.md)

A pair of openings joined into one: through one the place behind the
other is seen, and the player, bodies, rays and sounds go through with
their speed turned as the pair is turned. Placed in a level by hand or
onto walls at run time from code (a portal gun of a game).

Status marks: see [README](README.md).

## Decisions [planned]

In step 22 of the MVP, after explosions and destruction. The view through
a plane made here is the one [planar reflections](materials.md#reflections-planned)
(RF.2) use later: a mirror is a portal whose other end is itself, mirrored.

- **`Portal`** on a node: a rectangle (`width`, `height`) on the node's
  plane, facing its forward axis, and `linkedPortal` (a node with a
  `Portal`; a one-way pair is two portals where only one links). The
  transform through a pair maps the entrance to the exit turned half a
  circle about the exit's up, so what goes in face first comes out face
  first.
- **Seeing through.** For each portal in view (by its rectangle against
  the frustum, nearest first, up to the project limit `maxPortalViews`)
  the scene is drawn from the camera moved through the pair, with an
  oblique near plane on the exit so nothing behind the exit gets in, into
  a texture of `resolutionScale` of the screen; the portal surface reads
  it by screen position, so the picture lines up pixel to pixel with the
  world around. A portal view is a full view of the render graph (its own
  depth, ambient occlusion, transparent things, particles) and shares
  what does not depend on the camera (shadow maps, the decal grid, light
  clusters are built again for its frustum).
- **A portal in a portal.** A portal seen through another is drawn from a
  view moved twice, down to `maxRecursion` (2 by default); the deepest
  level shows the previous frame's picture of that portal, so a corridor
  of two facing portals goes on without a black hole.
- **Far portals are cheap.** Past `updateDistance` a portal renders every
  `updateEvery` frames, past `maxDistance` it shows its `closedColor`
  (or a game's material); a portal out of view draws nothing.
- **Going through.** A `RigidBody`, a `CharacterController` or a camera
  whose centre crosses the plane inside the rectangle between two steps
  is moved through the pair with its linear and angular velocity turned
  the same way, so falling into a floor portal and coming out of a wall
  portal flings it forwards with the speed it had. A character keeps world
  up: its yaw turns, and the camera of the player rolls back upright over
  `uprightSeconds` after a portal on a ceiling or a floor.
- **Half in, half out.** A body in the portal's frame does not collide with
  the wall the portal lies on (the portal's `surface` body, through the
  collision ignores of physics), and a kinematic copy of its colliders at
  the exit collides with what is there, so a box cannot go through a crate
  standing at the exit. Its mesh is drawn twice, the copy at the exit, each
  cut by the portal plane in the shader, so no half sticks out of the back
  of a wall. The camera never cuts the portal with its near plane: close to
  it the surface is drawn as a thin box on the camera's side.
- **Rays, sounds and paths go through too.** Raycasts of physics continue
  through a portal when `throughPortals` is set (lasers, sight of AI,
  the portal gun), up to `maxPortalHops`; sound sources within
  `soundRadius` of one portal are heard through the other as a second
  source moved through the pair, occluded by the rest of the path; a pair
  standing on navigation maps adds a link of [navigation](navigation.md)
  between them, so characters walk through.
- **Placing at run time.** `Portal::placeOn(hit)` puts the portal on a
  surface at a raycast hit: it fits only if its rectangle lies on a flat
  static surface on a layer of `portalSurfaces` (rays at the corners and
  the middle of the edges), slides inwards to fit near an edge and does
  not overlap the other portal of the pair; `false` when it does not fit.
  Opening and closing animate the rectangle (`openSeconds`).
- **A portal gun is a game's.** It is not a part every game needs, so the
  engine gives only what one is built from: a raycast through portals and
  `placeOn`. The showcase has its own gun as a script of its project (two
  actions, a ray from the camera, a pair made on the first shot), and the
  guide shows it line by line.

## Where the engine ends and the game begins

The engine shows, moves through and places portals. A portal gun, puzzles, which surfaces take portals in a level, the look of the
rim and the gun, and whether the player may shoot portals at all are the
game.

## From code

- `Portal`: every property, `placeOn(hit)`, `close()`, `isOpen()`,
  `throughTransform()`, events `onTravelled(node)`.
- `PhysicsQuery` raycast with `throughPortals`; the hit tells which
  portals the ray went through.

## Phases (a commit per phase)

### PT.1 The view through a plane

- The view moved through a pair with an oblique near plane into a texture,
  the portal surface reading it by screen position, the budget
  (`maxPortalViews`, distances, `updateEvery`), recursion with the
  previous frame at the bottom, `Portal` without travel. The showcase's
  script `Portal` (a trigger that loads another scene) becomes
  `SceneDoor`, since a game type cannot take the name of an engine type.
- Tests (OpenGL, read back): a red cube behind portal B is seen in portal
  A at the place the pair maps it to; a cube right behind the exit is not
  seen; a portal seen through a portal shows the level below at
  `maxRecursion` and the previous picture past it; portals past
  `maxPortalViews` draw the closed colour.

### PT.2 Going through

- Crossing between steps for bodies, characters and cameras, velocities
  turned, the wall ignored in the frame, the kinematic copy at the exit,
  the mesh drawn twice with the cut, the thin box near the camera,
  upright roll.
- Tests: a box falling into a floor portal comes out of a wall portal
  with the same speed turned forwards; a box going through at 20 to 240
  frames a second crosses exactly once and does not stick in the wall; a
  box cannot come out into a crate at the exit; a character walks through
  and keeps world up; the camera crossing the plane never shows a frame
  from behind the wall.

### PT.3 Rays, sounds, paths and placing

- Raycasts through portals, sound through portals, navigation links of a
  pair, `placeOn` with fitting and sliding, opening and closing.
- Tests: a ray through a pair hits a box behind the exit and names the
  portal; a source next to the exit is heard at the entrance louder than
  through the wall; an agent walks to a goal through the pair when it is
  shorter; `placeOn` fails on a small or a curved surface and slides in
  from an edge.

### PT.4 The editor

- The gizmo (the rectangle, the line to its pair), "Create > Portal pair",
  portals seen through in the editor view, the debug channel
  `rendering.portals` (views and budget).
- Tests: "Create > Portal pair" makes two linked portals; the editor view
  shows the picture through a pair without Play.

### PT.5 The corner of the showcase

- A test chamber with a pair of portals, a box and a button, a fling
  across a pit, a corridor of facing portals; the showcase's own portal gun
  (a script of its project over `placeOn`) given to the player in the
  showcase world to move fast between stands (a portal
  next to the spawn, the other wherever the player shoots it); signs with
  hints, as in every corner.

### PT.6 Documents

This file (marks [done]), rendering (portal views), physics (travel and
raycasts through portals), the guide "A pair of portals and a portal
gun", README.
