# Navigation and player control

[Русская версия](navigation.ru.md)

The map characters find paths on, and the player walking by a mouse
click. In the MVP together with characters' [AI](ai.md): it builds on
physics (step 6) and input actions.

Status marks: see [README](README.md).

## Decisions [planned]

- **A ready library**: building the map and finding paths is
  [Recast & Detour](https://github.com/recastnavigation/recastnavigation)
  (zlib). Recast builds the map from geometry, Detour finds paths and
  nearest points on it, DetourCrowd steers groups of agents around each
  other.
- **Three parts, each on its own**: the navigation map (a resource, knows
  nothing of the scene), the agent (a component that walks the map) and
  player control (a component that turns input into a movement target).
  The agent also serves enemies driven by a script, player control is
  only a source of targets.
- **Scripts get all of it**: a path from point to point, the nearest point
  of the map, a ray along the map, the target of an agent.

## Navigation map [planned]

- **A navigation region** is a `NavigationRegion3D` node: the static
  colliders of its branch on its `layers` are baked, what a character can
  stand on (a mesh without a collider is not walked by physics either).
  Parameters of the agent the map is built for: radius, height, max slope,
  step height; cell and tile size. **[done]**
- **How it is done** (NAV.1): `bakeNavigation` (the import library) takes
  the triangles of static bodies from the physics of the scene
  (`forEachStaticTriangle`, each with its node, so the branch filters them)
  and runs the tiled pipeline of Recast per tile: a height field, filters
  of low obstacles, ledges and low ceilings, erosion by the agent radius,
  regions, contours, polygons and a detail mesh, then the bytes of a
  Detour tile. The `.ynavmesh` file is a magic, the format version, the
  tile grid and the tiles. `NavigationWorld` builds a Detour mesh per
  region from its map (again when the resource changes) and asks the map
  that has both points of a query; a path whose corridor stops short of
  the target is no path. Heights of the map are exact to a cell height.
- **Baking** in the editor with a button in the region inspector, in the
  background, without stalling the window; the result is a `.ynavmesh`
  resource next to the scene, referenced by the region. A scene without a
  baked map works, path finding just finds nothing, and the log says so
  once.
- **Areas with a cost**: part of the geometry has its own area
  (`Walkable`, `Water`, `Road`...), an agent has a cost for each, so a path
  prefers the road and avoids water. The area list lives in the project
  settings. **[done]**
- **How it is done** (NAV.3b): the Navigation section holds up to 16 areas
  (a name, a cost, a gizmo colour), the first is always `Walkable`. A
  `NavigationSurface` gives its area to the colliders of its node and
  branch. When baking, a walkable triangle gets its area number plus one
  (zero is unwalkable for Recast); where two surfaces fall into one cell,
  Recast keeps the larger number, so a surface's area beats `Walkable` and
  the area lower in the list wins. A polygon of the map has its area and
  one flag bit for it. A query takes the costs of the settings, and the
  `areaCosts` of an agent go over them: another cost, or the flag of an
  area it does not walk taken out of the filter; agents with the same
  costs share a filter of the crowd. The map gizmo draws each area in its
  colour.
- **Links** are a `NavigationLink3D` node between two points (a jump off a
  ledge, a ladder, a rope): Recast does not find such places itself.
  **[done]**
- **How it is done** (NAV.3c): the links of the region's branch are baked
  as off-mesh connections of Detour (each tile takes those starting in
  it), with the area of the link and its number as the user id; the map
  keeps the links (ends, radius, kind, speed, jump height). An agent
  crosses a link itself, not by the crowd's straight move: when the next
  corner of its path is a link and the agent is within 2.5 radii of its
  start, it leaves the crowd, goes from where it stands to the far end in
  the time of the way at the link's speed (a jump adds a parabola
  `jumpHeight` high in the middle, a climb is the straight line), the node
  put there directly (a `CharacterController` follows the node), then
  joins the crowd again at the end and walks on. The map gizmo draws a
  link as its arc and the search circles at the ends.
- **Moving obstacles** (doors, crates) cut holes in the map at run time
  through tiles (DetourTileCache), without rebaking it whole. **[done]**
- **How it is done** (NAV.4a): the map is stored as the layers of
  DetourTileCache instead of ready tiles: baking stops after erosion,
  splits each tile into its floors (`rcBuildHeightfieldLayers`) and writes
  their cells (heights, areas, connections) uncompressed; the file also
  keeps the cell and tile size and the agent sizes. Loading puts the layers
  into a tile cache and builds the Detour tiles from them; a mesh process
  sets the area and flag of every polygon and adds the links to each tile.
  A `NavigationObstacle` (a box around its node, turned with it about the
  vertical, wider by the agent radius of the map) is a box obstacle of the
  cache; when it moves more than 5 cm or 2 degrees its hole moves, and
  `update` lets the cache rebuild the touched tiles. The map gizmo draws
  the holes as boxes.
- **The editor** draws the map over the scene as a debug view of the
  viewport (walkable surface, areas by colour, links as arcs).

## Agent [done]

- **The `NavigationAgent` component** on a `Node3D`: `destination`, speed,
  acceleration, turning to the direction of movement, avoidance radius,
  stopping distance. The path is recomputed when the target or the map changes.
- **Avoidance** is DetourCrowd: agents of one map do not walk through each
  other and pass in narrow places.
- **Movement through physics**: if the node has a character controller
  (step 6), the agent gives it the desired velocity, and gravity, steps and
  collisions stay with physics; without physics the agent moves the node
  itself along the height of the map.
- **Events to scripts**: arrived, no path found, stuck.
- **How it is done** (NAV.2): `NavigationWorld` keeps a Detour crowd per
  map, made with its first agent; an agent joins the crowd of the map
  under it (again when the map is rebuilt). Every `update` (after the
  `onUpdate` of components) the crowd is told where the nodes really are
  (physics or code moved them), steps, and each agent moves its node: a
  `CharacterController` gets the crowd's velocity and the fall speed
  (gravity while it is in the air), a node without one is put on the
  crowd's position. `setDestination` first asks for a path: without one
  it fires `onNoPath` and returns false. Arrived is closer than
  `stoppingDistance` across; stuck is walking without moving 10 cm for
  1.5 s, once until it moves again.
- **Gizmos** (debug channels of the scene view and the game view):
  `navigation.map` draws the baked maps (borders brighter),
  `navigation.agents` the avoidance radius, the path to the destination
  and the velocity of each agent. **[done]**

## Player control [done]

- **Walking by mouse click** is the `clickToMove` way of the
  `PlayerController` component, whose walking with keys is ready earlier
  (see [ready-made gameplay components](gameplay.md#walking-with-keys-playercontroller)):
  a ray from the main camera through the cursor, the hit point is brought
  to the nearest point of the navigation map, and the `NavigationAgent` of
  the same node walks there; holding the button updates the target; an
  optional target marker in the world.
- Pressing a movement key interrupts the click path, so both ways work
  together.
- **How it is done** (NAV.4b): `UiInputSystem` remembers where the
  pointer is on the game screen (in pixels; none while the cursor is
  locked), `Camera3D::screenRay` gives the ray through a point of the
  screen. A press of `clickAction` (and every 0.25 s while it is held)
  casts the ray from the controller's camera (or the main one) through
  the physics world, brings the hit to the nearest point of the map and
  gives it to the `NavigationAgent` of the node; while the agent walks,
  the controller does not move the character itself, and a movement key
  stops the agent. `clickMarker` is put at the target and shown while the
  player walks there. From code: `moveTo(point)`,
  `moveToScreenPoint(point)`.
- **The camera** does not belong to the controller: a third person, top
  down or first person camera is its own rig (see [cameras](cameras.md)),
  the controller takes only the direction from it.
- **Tests**: on a baked plane with an obstacle the path goes around it; an
  agent reaches the target and fires the event; two agents facing each
  other in a corridor pass; a click on a point off the map leads to the
  nearest point of the map; a movement key interrupts the click path.

## Where the engine ends and the game begins

The engine gives the map and its baking, path queries, the agent with
avoidance, areas, links, moving obstacles and walking by a click. Where a
character goes and why is the game: its [AI](ai.md) trees and scripts.

## From code

- `navigation()` (the scene's `NavigationWorld`): `findPath(from, to)`,
  `nearestPoint(point, maxDistance)`, `raycast(from, to)` along the map.
- `NavigationAgent`: `setDestination`, `stop`, `path()`,
  `remainingDistance()`, `isMoving()`; events `onArrived`, `onNoPath`,
  `onStuck`.
- `NavigationRegion3D`: the agent parameters, `map`.

## Phases (a commit per phase)

### NAV.1 The map and queries [done]

- Recast & Detour (zlib, in `licenses.txt`). `NavigationRegion3D` with the
  agent parameters; baking the colliders and meshes of its branch into a
  tiled Detour mesh (`bakeNavigation`, in the import library: a game only
  loads baked maps); the `.ynavmesh` resource (writer and loader, format
  version 1); the scene system `NavigationWorld` with the maps of active
  regions and the queries.
- Tests: on a plane with a box a path goes around it; a point off the map
  gives the nearest point on it; a ray along the map stops at the box; a
  step lower than the step height is walked, a higher one splits the map;
  a scene without a baked map finds no path and says so once; the file
  goes through writing and loading unchanged.

### NAV.2 The agent [done]

- `NavigationAgent` on DetourCrowd: through a `CharacterController` when
  the node has one, otherwise moving the node along the height of the map;
  turning to the movement; events.
- Tests: an agent reaches its target and fires `onArrived`; an unreachable
  target fires `onNoPath`; two agents facing each other in a corridor
  pass; an agent with a controller walks up steps by physics; a blocked
  agent fires `onStuck`.

### NAV.3a Baking in the editor [done]

- The bake button of the region inspector: the colliders are taken at
  once, Recast bakes in its own thread with progress and cancel, the
  `.ynavmesh` goes next to the scene (or over the region's former file)
  and into `map` as one undoable edit.
- Tests (logic without the interface): baking writes the resource and the
  region references it, undone in one step; the edited scene finds paths
  on it at once; a cancelled bake writes nothing.

### NAV.3b Areas [done]

- Areas with costs in the project settings, the area of a collider, the
  costs of an agent; gizmos of areas by colour.
- Tests: a path prefers a cheaper area; an area an agent excludes is not
  walked.

### NAV.3c Links [done]

- `NavigationLink3D` between two points and agents crossing it (a jump
  arc, a climb at its own speed); links drawn as arcs.
- Tests: a link joins two separate platforms; an agent crosses it and
  arrives.

### NAV.4a Moving obstacles [done]

- The map as layers of DetourTileCache; `NavigationObstacle` cutting the
  tiles at run time; holes on the map gizmo.
- Tests: a placed obstacle turns the path aside, a removed one gives the
  way back.

### NAV.4b Walking by a click [done]

- `clickToMove` of the `PlayerController` with an optional target marker:
  a ray from the main camera through the pointer.
- Tests: a click leads the player to the point; a click off the map leads
  to the nearest point of the map; a movement key interrupts the click
  path.

### NAV.5a The paths room [done]

- A room "Paths" through a portal at the east wall of the village, its map
  baked by the generator next to the scene: two groups of dummies pass in
  a 3 m corridor, one climbs a ladder onto a ledge and jumps down the
  other side, one keeps off a costly swamp, a crate (a moving obstacle)
  can be carried into the corridor, a corner walked by a click from above;
  the navigation gizmos are on in the game view.
- Test: the map is loaded and finds a path along the corridor, a dummy
  walks the corridor, the climber gets onto the ledge.

### NAV.5b The strategy room [done]

- A room "Strategy" through a portal in the paths room: the view from
  above with the cursor, twelve dummies as units; the left mouse button
  selects them with a frame (or one by a click), the right one sends the
  selection in a formation through a maze, up a ladder onto a tower and by
  jumps onto low platforms; a button goes back. The units are the dummy
  prefab, the formation and selection are a script of the showcase.
- `Camera3D::worldToScreen`, the reverse of `screenRay`.
- Test: a frame over the whole screen selects all units and shows their
  rings, an order to the tower brings units up the ladder, a click on
  nothing clears the selection; a world point goes to the screen and back
  along the ray.

### NAV.5 The showcase and documents

- A room of the showcase: characters that walk around each other, climb
  by links, keep off costly areas and come to a carrot the player picks
  up and carries; a crate that blocks the way; a zone for walking by a
  click. A room seen from above, as in a strategy game: many units are
  selected with a frame and sent somewhere, they go through a maze, climb
  ladders and jump onto low ledges by links without pushing each other. Together with the AI phases: a second boxing ring with a dummy
  that fights back (health on both sides, the loser falls, see
  [AI](ai.md)).
  Documents: this file (marks [done]), scene, project, the guide
  "Characters that walk around obstacles", README.
