# Hair and fur

[Русская версия](hair.ru.md)

Hair of characters and fur of animals: how it is drawn and how it moves.

Status marks: see [README](README.md).

## Decisions [planned]

- **Hair cards, as games do it**: hair is a mesh of strips (cards) with a
  hair texture, made in a modelling tool and imported with the model.
  The engine draws them with the `Hair` surface shader; there is no
  special hair object, a card mesh is an ordinary `MeshRenderer` on the
  model's skeleton.
- **The `Hair` shader**: two shifted highlights along the strand (the
  primary white one and the coloured secondary one of the Marschner
  model, computed from the strand direction of the tangent or of a flow
  map), light scattered through thin hair from behind, a root to tip
  gradient, colour and its variation by an ID map, alpha from the
  texture. Transparency without sorting: alpha tested where it is solid
  and dithered at the edges, smoothed by TAA
  ([post-processing](post-processing.md) PP.3); shadows by the same
  alpha test. Hair quality of the [graphics settings](graphics-settings.md):
  `Low` alpha test only, `High` dithering.
- **Secondary motion with spring bones** (`SpringBones` component on a
  skeleton): chains of bones (a ponytail, a braid, a tail, ears, a cloak's
  hem) follow their animated pose with stiffness, damping, gravity and
  drag, collide with spheres and capsules (head, shoulders, body), and
  feel wind once [wind](noise.md) comes. Runs after the animation and
  before IK ([animation](animation.md)), on the CPU, with a fixed step so
  it is the same at any frame rate.
- **Fur with shells** (`Fur` surface shader and `FurShells` component):
  the mesh is drawn several times pushed out along the normal, each shell
  cutting the fur texture thinner, with length, density, gravity droop and
  the same highlights as hair: short fur of animals and creatures, cheap
  enough for many of them. Shells follow the skin, so they bend with the
  skeleton.
- **Not here**: strand hair (thousands of simulated curves drawn as
  lines) belongs to the photorealism stage after the MVP; it needs
  compute shaders (Vulkan). Spring bones are not cloth: a cloak as a
  cloth is [cloth](cloth.md).

## From code

Every property of the shaders through materials (`MaterialOverrides`:
wet hair, a colour change), `SpringBones` stiffness and gravity per
chain, `reset()` after a teleport so hair does not fly; `FurShells`
count and length.

## Where the engine ends and the game begins

The engine draws hair and fur, moves spring chains and gives the shaders
and components. The hairstyles, their cards and textures, which bones
swing and how stiff are the game's content.

## Phases (a commit per phase)

### HR.1 The hair shader

- The `Hair` surface shader (highlights, scattering, gradient, ID
  variation, alpha test and dithering), the hair quality choice, a hair
  material template.
- Tests: the highlight moves along the strand direction, not with the
  normal only; dithering leaves no sorted transparent draw; shadows of
  cards follow the alpha; `Low` gives alpha test only.

### HR.2 Spring bones

- `SpringBones` with chains, stiffness, damping, gravity, colliders, a
  fixed step, `reset()`; the gizmo of chains and colliders in the editor.
- Tests: a chain hangs down under gravity and comes back to the pose with
  stiffness; a sphere collider keeps the chain outside it; the result is
  the same at 30 and 144 frames per second; `reset()` puts it in the pose
  at once.

### HR.3 Fur shells

- `FurShells` and the `Fur` shader: shells drawn as instances, length,
  density, droop, highlights.
- Tests: the shell count is the number of instanced draws; longer fur
  covers more pixels around a sphere; droop bends the outer shells down.

### HR.4 The hair corner of the showcase and documents

- The character of the animation corner gets hair cards and a ponytail
  on spring bones, and an animal with fur; signs tell what to look at.
- Documents: this file (marks [done]), materials (the shaders), animation
  (the order: animation, springs, IK), the guide "Hair and fur", README.
