# World streaming

[Русская версия](streaming.ru.md)

Several scenes open at once and parts of a world loaded and unloaded as
the player moves: large levels and open worlds without a loading screen,
and shared parts (the player, the interface) kept while levels change.

Status marks: see [README](README.md).

## Decisions [planned, after the MVP]

Builds on the game tree with global nodes (B.2), loading in the
background (B.7) and the package (B.4).

- **A world is a scene with cells.** A `WorldStreamer` node holds a list of
  cells: each is a `.yscene` (a sub scene) with bounds in the world, and is
  loaded additively under the streamer when a streaming source (the main
  camera by default, or nodes with `StreamingSource`, several for split
  screen or important objects) comes within its `loadDistance`, and
  unloaded beyond `unloadDistance` (larger, so a player on a border does
  not make a cell blink). Loading runs in the background through
  `SceneRequests::loadAsync`'s machinery; a cell appears when its
  resources are in memory, and a budget of cells loading at once keeps
  frames smooth.
- **Cells are made in the editor, not by hand**: "Split into cells" cuts the
  selected branch of a level into a grid of cells (size per world, nodes go
  to the cell of their position, big ones to a shared cell), and the
  editor opens the world with all cells for editing or only the cells
  near the camera for very large worlds. Each cell is an ordinary scene
  file, so version control merges work per cell.
- **References across cells** are by node ID through the streamer: a
  reference to a node of an unloaded cell is empty until the cell loads,
  and `onCellLoaded` lets a script wait for it. Physics bodies of a cell
  are added to and removed from the world with it.
- **Levels of detail of a far world**: a cell may have a `proxy` (a
  simplified mesh or a baked impostor) drawn while the cell is unloaded,
  so mountains stay on the horizon.
- **State survives unloading** where the game asks: a component with
  `persistent` writes its saved properties into the world's state when its
  cell unloads and reads them when it loads (an opened chest stays open);
  the same state goes into saves (`SaveData`).
- **Large coordinates**: positions far from the origin lose float
  precision, so the streamer can move the origin (all nodes and physics
  shifted at once, events `onOriginShift`) when the camera goes past a
  distance; doubles in the scene are not planned.
- **Additive scenes without cells**: `scenes().loadAdditive(scene)` and
  `unloadAdditive` for any scene (an interior entered through a door, a
  menu over a level); cells are this plus the streamer's rules.

## Where the engine ends and the game begins

The engine loads, unloads and keeps the state of cells, moves the origin
and gives the editor tools. How a world is split, what persists and how
far a player sees is the game.

## From code

- `WorldStreamer`: cells, distances, `isLoaded(cell)`, `forceLoad(area)`
  (before a teleport), events `onCellLoaded`, `onCellUnloaded`,
  `onOriginShift`.
- `scenes().loadAdditive`, `unloadAdditive`, `loadedScenes()`.

## Phases (a commit per phase)

### WS.1 Additive scenes

- `loadAdditive`, `unloadAdditive`, several loaded scenes under the game
  tree, IDs kept unique across them, physics bodies with their scene.
- Tests: an additive scene appears with its nodes and bodies and goes with
  them; a reference into an additive scene resolves while it is loaded and
  is empty after; loading in the background keeps the frame running.

### WS.2 The streamer and cells

- `WorldStreamer`, `StreamingSource`, distances with the gap, the budget,
  `forceLoad`, events.
- Tests: walking a source along a line loads the cells ahead and unloads
  the ones behind; standing on a border does not reload a cell; no more
  cells load at once than the budget; `forceLoad` makes an area ready
  before a teleport.

### WS.3 State, proxies and the origin

- `persistent` components and the world state in saves, cell proxies,
  moving the origin.
- Tests: a changed persistent property survives unloading and loading its
  cell and a save; an unloaded cell draws its proxy; after an origin shift
  bodies keep their relative positions and velocities.

### WS.4 Editor and documents

- "Split into cells", editing a world with all or near cells, the cell
  grid in the viewport; this file (marks [done]), build (cells in the
  package), the guide "A large world", README.
- Tests (logic without the interface): splitting puts each node into the
  cell of its position and a large node into the shared cell; saving a
  world writes only changed cells.
