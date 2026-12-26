# Characters' AI

[Русская версия](ai.ru.md)

What enemies, allies and animals decide to do: behaviour trees with a
blackboard, perception (sight, hearing, memory) and factions. Walking
itself is [navigation](navigation.md); this part chooses where to walk and
what to do there.

Status marks: see [README](README.md).

## Decisions [done]

In the MVP together with navigation (agents walk the navigation map),
after animation (an action may play an animation).

- **Behaviour trees, one way for all.** A tree is the resource `.ybehavior`
  (no scene in it); the `BehaviorAgent` component runs it on its node. A
  state machine is a tree too (a selector of guarded branches), so there
  is one tool to learn, debug and draw. A tree runs a few times a second
  (`tickRate`, 10 by default, spread over frames so 100 agents do not tick
  in one frame), not every frame; actions that move do it every frame on
  their own.
- **Nodes are types in the registry**, like components: a node type is a
  class with its fields and a function `tick` that returns
  `Success`, `Failure` or `Running`. The engine gives composites
  (`Sequence`, `Selector`, `Parallel`, `RandomSelector`), decorators
  (`Invert`, `Repeat`, `Cooldown`, `TimeLimit`, `Condition` that aborts a
  running branch when it changes) and leaves (`MoveTo` and `Flee` through
  `NavigationAgent`, `Wait`, `LookAt`, `PlayAnimation`, `CallMethod` of a
  component of the node, `SetValue`, `Log`). A game adds its own leaves
  in C++ or Luau as registered types; they appear in the editor like the
  engine's.
- **A blackboard** per agent: named values (`PropertyValue`, so numbers,
  vectors, node references) that nodes read and write; keys and their
  types are declared in the tree, so a typo is found when the tree loads,
  not in the middle of a fight. Scripts read and write it too.
- **Perception** is the `Perception` component: sight (a cone: angle,
  range, eye offset; a ray through the physics world by a layer mask
  confirms a target is not behind a wall; a target seen at the edge is
  noticed slower), hearing (`ai().noise(position, loudness, source)` from
  steps, shots, a thrown stone; walls damp it by a factor), and memory
  (the last known position and when, forgotten after `memorySeconds`).
  What it perceives goes to the blackboard and to events (`onSeen`,
  `onLost`, `onHeard`). Targets are nodes with the `Perceivable` component
  (a player, a decoy), so the AI does not scan every node.
- **Factions** in the project settings: a list of factions and a table of
  attitudes (hostile, neutral, friendly) like the layer collision matrix;
  an agent and a perceivable have a faction, and perception reports the
  attitude with each target.
- **Debugging in Play**: the tree of a selected agent is shown with the
  running branch lit and the last result of each node; perception is a
  debug channel of the viewport (cones, rays, heard noises, last known
  positions).
- **Editing**: first a tree panel (an indented tree with drag and drop,
  node menu by categories, the fields of the selected node in the
  inspector); a graph view comes later on the graph editor shared with
  the shader graph and visual scripts, over the same resource.

## Behaviour trees [done]

- **A node type is registered like a component**:
  `registry.registerBehaviorNode<T>()` with its fields as properties, a
  category and descriptions (the kind `TypeKind::BehaviorNode`). `T`
  derives from `BehaviorLeaf`, `BehaviorDecorator` (one child) or
  `BehaviorComposite` (one child or more) and overrides `tick`, and if it
  needs to, `onStart` (the node starts after rest) and `onAbort` (a running
  node is stopped from above). Every agent builds its own nodes, so a node
  keeps its state (which child runs, when it started) in itself. Types of a
  game module go away with the module (`removeModule`). **[done]**
- **The file** `.ybehavior` ("BehaviorTree" version 1): `keys` (name, type
  out of `Bool`, `Int`, `Float`, `String`, `Vector3`, `Node`, and the
  initial value) and `root` (a node: `type`, `fields`, `children`). The
  resource keeps the fields of each node as JSON, as scene files keep
  components: the types are known only to the registry with the game's
  module, so the fields are read when the tree is built. A node of an
  unknown type stays in the file as it was. **[done]**
- **Building** (`buildBehaviorTree`) checks what can be checked before a
  fight: a type that is not a node, a wrong number of children, a field of
  a wrong type, a key declared twice or of a type a blackboard does not
  hold, and a field with the hint `BlackboardKey` naming a key the tree
  does not declare. Any of them is an error with the reason, and the agent
  has no tree. A node of an unknown type becomes a node that fails, with
  one message in the log on its first run. **[done]**
- **Composites**: `Sequence` remembers its running child and does not
  repeat those that already succeeded; `Selector` starts from its first
  child every tick and aborts the running branch when an earlier one
  succeeds or runs, so a selector of branches guarded by `Condition` is a
  state machine with priorities; `RandomSelector` shuffles its order on
  every start; `Parallel` runs all children and stops at the decisive
  result (`succeedWhen` All or Any). **Decorators**: `Invert`, `Repeat`
  (one pass of the child a tick, `count` 0 is forever), `Cooldown` (fails
  without its child for `seconds` after it finished), `TimeLimit`,
  `Condition` (checks a key every tick, aborts its branch the moment the
  check fails; IsTrue, IsFalse, Equal, NotEqual, Greater, Less). **[done]**
- **The agent and the system**: `BehaviorAgent` builds its tree at the
  first need (the first tick or `blackboard()`) and again when the file or
  the registry changes; the blackboard gets the keys of the tree, a value
  of another type or under another key is not written. `BehaviorSystem`
  ticks an agent at most `tickRate` times a second and once a frame, with
  the time since its last tick; after a long frame it is one tick, not a
  queue. The first tick of each new agent is shifted by its share of the
  period (steps of the golden ratio), so 100 agents at 10 a second tick 16
  or 17 a frame at 60 frames. A finished tree reports `onTreeFinished` and
  starts over if `loop`, otherwise it stands until `restart()`. Between
  ticks every frame calls `onFrame` of the running nodes, so an action
  such as turning is smooth while decisions are rarer. Leaves share the
  navigation agent of the node by name (`claim`, `release` of the context,
  `kMovementResource`): an aborted `MoveTo` releases the agent, and it is
  stopped at the end of the tick only if no other leaf claimed it in the
  same tick, so a branch that takes over is not stopped by the branch it
  aborted. **[done]**
- **Leaves** (`yqlora::behavior`). A target is a blackboard key: a point
  (`Vector3`) or a node the leaf follows. `MoveTo` walks through the
  `NavigationAgent` of the node: running while it walks, success on
  arrival, failure without a path or when it is stuck (`isStuck`); it
  plans again when a followed node moved more than `repathDistance`, and
  its abort stops the agent. `Flee` walks to the nearest point of the map
  `distance` away from the threat on the other side. `Wait` waits
  `seconds` plus a random part up to `randomSeconds`. `LookAt` turns the
  node about the vertical at `turnSpeed` every frame and succeeds when it
  faces the target. `PlayAnimation` plays on the `AnimationPlayer` of the
  node or the first one in its branch (a character has it on the root of
  its model), on a layer or as the main motion, and with `waitUntilDone`
  runs for one length of the animation. `CallMethod` calls a method of a
  component (or of the node) by the registry, with an argument from a key
  and the answer into a key; a bool no is a failure. `SetValue` writes a
  value typed as text by the type of the key, or a copy of another key.
  `Log` writes a message with a key's value. Resources named by the fields
  of a tree (animations) go into the game's package with it. **[done]**

## Perception and factions [done]

- **`AiWorld`**, the system of the scene: every `Perception` looks around
  `kPerceptionRate` (10) times a second, spread over frames like the ticks
  of trees; `noise(position, loudness, source)` is heard at once. Scripts
  reach it as `ai()`. **[done]**
- **Sight**: a target is a node with `Perceivable` (its `aimOffset` is the
  point the rays look at). It is visible when it is within `sightRange`,
  inside the cone `sightAngle` around the forward of the node from the
  eyes `eyeOffset`, and a ray through the physics world on `sightMask`
  hits nothing or the target's own branch. Visible is not yet noticed: the
  character has to look `noticeSeconds` at a target in front and up to
  `kEdgeNoticeFactor` (3) times longer at the edge of the cone; then
  `onSeen`. A noticed target out of sight is `onLost`, and its last
  position is remembered for `memorySeconds`. **[done]**
- **Hearing**: a noise is heard when its `loudness` (metres) is at least
  the distance to the ears; a wall between them (a ray on `sightMask` that
  hits something other than the source) multiplies it by `wallDamping`.
  `onHeard(position, source)`. A target that stops being perceivable
  (its `Perceivable` is switched off or removed) is no longer visible and
  goes to memory as if lost from sight. **[done]**
- **The blackboard**: with a `BehaviorAgent` on the node, perception
  writes `targetKey` (the nearest visible target whose attitude is
  `targetAttitude`, empty when none), `lastKnownKey` (where such a target
  was seen last; written only while it is in sight, so a tree that has
  searched the place may clear it) and `heardKey` (where the last noise
  came from). A key the tree does not declare is skipped. **[done]**
- **Factions**: the project settings section AI has `factions` and
  `attitudes`, rows of a pair and its attitude, both ways. A faction is
  friendly to itself, different ones are neutral without a row, and no
  faction is neutral to everyone. `Perception::attitudeTo(node)` and
  `ai().attitude(a, b)`. The settings show the attitudes as a table of
  factions, like the layer collision matrix; picking the default attitude
  of a pair removes its row. **[done]**

## Editor and debugging [done]

- **The panel "Behaviour tree"** (`BehaviorTreePanel`, logic in
  `BehaviorEditing` without the interface) opens the tree selected in Files
  or the tree of the behaviour agent of the selected node. On the left the
  blackboard keys (name, type, initial value; renaming a key renames it in
  every field that reads it) and the nodes indented: a node is dragged onto
  a node that takes children to become its last child, onto another to go
  before it; the menu of a node adds children by shelves (composites,
  decorators, leaves and the game's shelves) and deletes. On the right the
  fields of the selected node, with the keys of the tree offered for
  fields that read a key. Edits are commands of the common history and go
  to the resource cache at once; the files are written on save, with the
  scene. A node is addressed by the numbers of children from the root
  (`BehaviorPath`). **[done]**
- **A node whose type is not loaded** is shown in red as not loaded with
  the name of its type, takes no children and stays in the file as it was.
  **[done]**
- **In Play** the panel shows the agent of the selected node when it runs
  the open tree: the running branch in blue, the last result of every
  other node in green or red (`behaviorNodeStates`, `runningBehaviorPath`),
  and the values of its blackboard instead of the initial ones. **[done]**
- **Files** create a tree ("Behaviour tree": a sequence with one wait, so
  it builds at once). **[done]**
- **The debug channel** `ai.perception` of the viewport: sight cones, rays
  to targets (yellow while noticing, red when noticed), spheres where
  targets were last seen and circles of noises heard in the last 1.5
  seconds, as large as their loudness. **[done]**
- A graph view over the same resource comes with the graph editor shared
  with the shader graph and visual scripts, after the MVP. **[planned]**

## Where the engine ends and the game begins

The engine gives trees, the blackboard, the standard nodes, perception,
factions and their debugging. Which enemies a game has, how they fight,
hide or call for help is the game: its trees and its own leaves. Ready
trees (patrol, chase, flee) are templates of content, not code of the
engine.

## From code

- `BehaviorAgent`: `tree`, `blackboard().get/set`, `restart`, `setPaused`,
  `runningNode()`; the event `onTreeFinished`.
- `Perception`: `visibleTargets()`, `canSee(node)`, `lastKnownPosition(node)`,
  `forget(node)`; `ai().noise(...)`, `ai().attitude(a, b)`.
- A game's node type: a class from `BehaviorLeaf` (or a decorator, a
  composite) with `tick(BehaviorContext&)`, registered with
  `registry.registerBehaviorNode<T>()` and its fields as properties.

## Phases (a commit per phase)

### AI.1 Trees and the blackboard [done]

- `.ybehavior` loader and writer, node records in a registry, composites
  and decorators, the blackboard with declared keys, `BehaviorAgent` with
  the tick rate spread over frames, `BehaviorSystem`.
- Tests: a sequence stops at the first failure and a selector at the first
  success; `Running` resumes the same leaf next tick; a `Condition` aborts
  its running branch when the value changes; an undeclared key is an
  error when loading; 100 agents with rate 10 at 60 frames tick about 17
  per frame; an unknown node type is kept in the file and fails at run
  time with one message.

### AI.2 Standard leaves [done]

- `MoveTo`, `Flee`, `Wait`, `LookAt`, `PlayAnimation`, `CallMethod`,
  `SetValue`, `Log`, leaves from C++ types. Leaves from Luau types come
  with Luau after the MVP. **[planned]**
- Tests: `MoveTo` is `Running` while the agent walks and `Success` on
  arrival, `Failure` without a path; `CallMethod` calls a method of a
  component and returns its bool; a game's leaf registered from code runs.

### AI.3 Perception and factions [done]

- `Perception`, `Perceivable`, sight with rays, hearing with damping,
  memory, factions and attitudes in the project settings, events and
  blackboard values.
- Tests: a target in the cone and in range is seen, behind a wall it is
  not, outside the angle it is not; a noise louder than the distance is
  heard, through a wall only if loud enough; the last known position stays
  after losing sight and is forgotten after `memorySeconds`; a friendly
  faction is reported as friendly.

### AI.4 Editor and debugging [done]

- The tree panel, creating `.ybehavior` in Files, the debug view of the
  running tree in Play, the perception debug channel, the table of
  faction attitudes in the project settings.
- Tests (logic without the interface): moving a node in the tree is
  undone; the running branch reported to the panel matches the agent; a
  node whose type disappears is shown as missing and kept.

### AI.5 Documents [done]

This file (marks [done]), scene (components), project settings (factions),
scripting (nodes from code), the guide "An enemy that patrols and
chases", README. In the showcase: a second boxing ring beside the first
with a dummy driven by a tree that keeps inside the ring and punches
back; both have health; the player who loses respawns at the start, the
dummy that loses falls as a ragdoll pushed back by the last punch and
comes back after a while. The room of characters of
[navigation](navigation.md) gets perception: they notice the carrot in
the player's hands and follow it.

Done so: the second ring of the workshop (first person in the gloves, the
`MeleeFighter` script of the showcase, the tree `ai/Ring Fighter.ybehavior`,
sparks at every hit) and the AI yard behind a door of the village (third
person): three guards on one tree `ai/Guard.ybehavior` with their own posts
see, chase and punch, search the last seen place and turn to a noise; the
player crouches behind low crates (the point the eyes look at goes down),
running is heard further than walking, a thrown stone makes a noise where
it falls, and the player punches back; in the pen four dummies on
`ai/Follower.ybehavior` follow the carrot only while it is in the player's
hands, up a ladder link, around the swamp and the crate.
