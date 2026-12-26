# Characters' AI

[Русская версия](ai.ru.md)

What enemies, allies and animals decide to do: behaviour trees with a
blackboard, perception (sight, hearing, memory) and factions. Walking
itself is [navigation](navigation.md); this part chooses where to walk and
what to do there.

Status marks: see [README](README.md).

## Decisions [planned]

In the MVP together with navigation (agents walk the navigation map),
after animation (an action may play an animation).

- **Behaviour trees, one way for all.** A tree is the resource `.ybehavior`
  (no scene in it); the `BehaviorAgent` component runs it on its node. A
  state machine is a tree too (a selector of guarded branches), so there
  is one tool to learn, debug and draw. A tree runs a few times a second
  (`tickRate`, 10 by default, spread over frames so 100 agents do not tick
  in one frame), not every frame; actions that move do it every frame on
  their own.
- **Nodes are records in a registry**, like particle modules: a node type
  is a record with its fields and a function `tick` that returns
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

## Where the engine ends and the game begins

The engine gives trees, the blackboard, the standard nodes, perception,
factions and their debugging. Which enemies a game has, how they fight,
hide or call for help is the game: its trees and its own leaves. Ready
trees (patrol, chase, flee) are templates of content, not code of the
engine.

## From code

- `BehaviorAgent`: `tree`, `blackboard().get/set`, `restart`, `pause`,
  `runningNode()`; events `onTreeFinished`.
- `Perception`: `visibleTargets()`, `canSee(node)`, `lastKnownPosition(node)`,
  `forget(node)`; `ai().noise(...)`, `ai().attitude(a, b)`.
- A game's node type: a record and `tick(BehaviorContext&)`, registered
  with `registry.registerBehaviorNode<T>()`.

## Phases (a commit per phase)

### AI.1 Trees and the blackboard

- `.ybehavior` loader and writer, node records in a registry, composites
  and decorators, the blackboard with declared keys, `BehaviorAgent` with
  the tick rate spread over frames, `BehaviorSystem`.
- Tests: a sequence stops at the first failure and a selector at the first
  success; `Running` resumes the same leaf next tick; a `Condition` aborts
  its running branch when the value changes; an undeclared key is an
  error when loading; 100 agents with rate 10 at 60 frames tick about 17
  per frame; an unknown node type is kept in the file and fails at run
  time with one message.

### AI.2 Standard leaves

- `MoveTo`, `Flee`, `Wait`, `LookAt`, `PlayAnimation`, `CallMethod`,
  `SetValue`, `Log`, leaves from C++ and Luau types.
- Tests: `MoveTo` is `Running` while the agent walks and `Success` on
  arrival, `Failure` without a path; `CallMethod` calls a method of a
  component and returns its bool; a game's leaf registered from code runs.

### AI.3 Perception and factions

- `Perception`, `Perceivable`, sight with rays, hearing with damping,
  memory, factions and attitudes in the project settings, events and
  blackboard values.
- Tests: a target in the cone and in range is seen, behind a wall it is
  not, outside the angle it is not; a noise louder than the distance is
  heard, through a wall only if loud enough; the last known position stays
  after losing sight and is forgotten after `memorySeconds`; a friendly
  faction is reported as friendly.

### AI.4 Editor and debugging

- The tree panel, creating `.ybehavior` in Files, the debug view of the
  running tree in Play, the perception debug channel.
- Tests (logic without the interface): moving a node in the tree is
  undone; the running branch reported to the panel matches the agent; a
  node whose type disappears is shown as missing and kept.

### AI.5 Documents

This file (marks [done]), scene (components), project settings (factions),
scripting (nodes from code), the guide "An enemy that patrols and
chases", README. In the showcase: a second boxing ring beside the first
with a dummy driven by a tree that keeps inside the ring and punches
back; both have health; the player who loses respawns at the start, the
dummy that loses falls as a ragdoll pushed back by the last punch and
comes back after a while. The room of characters of
[navigation](navigation.md) gets perception: they notice the carrot in
the player's hands and follow it.
