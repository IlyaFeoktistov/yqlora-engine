# Multiplayer

[Русская версия](networking.ru.md)

Games for several players over a network: a server that owns the truth,
clients that see it smoothly and feel their own input at once, objects
and calls that cross the network, and tools to test all that on one
machine.

Status marks: see [README](README.md).

## Decisions [planned, after the MVP]

- **Server authority.** One process is the server (a dedicated server
  without a window, or a host that is also a client); it runs the game,
  clients send input and receive state. Cheating by a modified client
  changes nothing on the server. Peer to peer without a server is not
  planned.
- **Transport behind an interface**: `NetTransport` with reliable ordered,
  reliable unordered and unreliable channels. The first one is ENet (MIT,
  UDP, small, builds on every platform of the engine) with encryption of
  packets (libsodium, ISC) after a key exchange; Steam networking and its
  relays come with the store integration as another transport, behind the
  same interface.
- **What crosses the network is declared in the registry**, the one
  source of truth about types: a property gets `.replicated()` (with how
  often and how precisely: a position quantized to millimetres, an angle
  to 16 bits), a method gets `.rpc(Server | Owner | AllClients,
  reliable)`. Scripts in C++ and Luau declare theirs the same way; nothing
  is listed twice.
- **`NetworkObject`** on a node marks a replicated branch: its network ID,
  its owner (the server or a client) and its prefab, so a client spawns
  the same prefab when the server spawns it (`network().spawn(prefab,
  owner)`), and removes it when the server destroys it. Nodes placed in
  the level are matched by their scene IDs without spawning.
- **Snapshots with deltas**: the server sends each client, at the tick
  rate (30 by default), the changed replicated values of the objects
  relevant to it (by distance and by game rules: `isRelevantTo(client)`),
  as deltas against the last snapshot the client acknowledged, so a lost
  packet costs no resend. A bandwidth budget per client sends the most
  important objects first.
- **Smooth remote objects**: a client shows others in the past by an
  interpolation delay (two ticks), between snapshots, so they move
  smoothly through lost packets; physics bodies of others are kinematic
  on clients.
- **Prediction for the own player**: input is sampled in fixed steps
  with a tick number; the client runs its own character at once
  (`CharacterController` and `PlayerController` are deterministic for a
  step and input), keeps the history, and when the server's state for a
  tick arrives it rewinds to it and replays the newer inputs, correcting
  smoothly if they differ. The server keeps a short history of
  positions to check hits at the time the client saw them (lag
  compensation for `PhysicsQuery` raycasts).
- **Sessions**: `network().host(port, maxPlayers)`, `join(address)`,
  `disconnect()`, events of players joining and leaving, a LAN discovery
  by broadcast; matchmaking, lobbies over the internet and NAT traversal
  are services (Steam, a game's own server) through the transport.
- **Testing on one machine**: Play can start several copies - a server
  and N clients - each its own scene and window tab in the editor,
  connected through an in-process transport, with a network simulator
  (lag, jitter, loss, bandwidth) in the Play menu; network statistics
  (bytes per second, ping, packet loss) are counters of the overlay.

## Where the engine ends and the game begins

The engine connects players, replicates declared values, calls remote
methods, predicts the own player and gives the tools. Which game rules
run on the server, what each player may see and do, and how players find
each other is the game.

## From code

- `network()`: `host`, `join`, `disconnect`, `isServer()`, `isClient()`,
  `localPlayer()`, `players()`, `spawn`, `destroy`; events.
- `NetworkObject`: `owner()`, `isLocallyOwned()`, `networkId()`.
- In the registry: `.replicated(...)` on properties, `.rpc(...)` on
  methods; calling an RPC method on a client sends it.

## Phases (a commit per phase)

### NET.1 Transport and sessions

- `NetTransport`, ENet with encryption, the in-process transport,
  `network()` with host, join, disconnect, players and their events, LAN
  discovery, the network simulator.
- Tests: a client connects to a host in the same process and both see the
  player list; reliable messages arrive in order under 20% simulated loss;
  unreliable ones may drop but never arrive twice; a disconnect is noticed
  within its timeout.

### NET.2 Replication

- `.replicated()` with quantization, `NetworkObject`, spawning by prefab,
  matching level nodes, snapshots with deltas and acknowledgements,
  relevancy, the bandwidth budget.
- Tests: a value changed on the server reaches the client; an unchanged
  value is not sent again; a spawned prefab appears and a destroyed one
  disappears on the client; an object out of relevancy is not sent; a
  lost snapshot does not break the next delta.

### NET.3 Remote calls

- `.rpc(...)` with targets and reliability, owner checks on the server.
- Tests: a client RPC to the server runs there with the client as the
  caller; a call to an object the client does not own is refused; an
  `AllClients` call runs on every client once.

### NET.4 Interpolation and prediction

- The interpolation delay of remote objects, fixed step input with ticks,
  prediction and replay of the own character, smooth correction, lag
  compensation of raycasts.
- Tests: a remote object moving at constant speed is shown moving smoothly
  under jitter; with 100 ms simulated lag the own player moves the frame
  the key is pressed; a server correction moves the predicted position to
  the server's within the correction time; a raycast at the client's view
  time hits a target that has moved since.

### NET.5 Editor and statistics

- Play with a server and clients, the simulator in the Play menu, network
  counters in the overlay, replication flags in the inspector.
- Tests (logic without the interface): Play with two clients creates three
  connected scenes; stopping Play closes them all.

### NET.6 Documents

This file (marks [done]), reflection (replication attributes), scripting
(RPCs), build (dedicated server), the guide "Two players over a network",
README.
