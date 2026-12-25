# Examples

[Русская версия](README.ru.md)

`scripts/` is a game module with example scripts, built with the repository
(`YQLORA_BUILD_EXAMPLES`, on by default):

- `Rotator` turns its node around an axis; its fields (speed with a range,
  axis) show up in the inspector.

It is built with `yqlora_add_game_module`, the same rules a project gets
through the SDK, and the tests load it. To use an example in a project,
copy its file anywhere into the project: the editor builds every `.cpp`
there, and the script registers itself (`YQLORA_REGISTER_SCRIPT`; see
[first script](../docs/guide/first-script.md)).

## Showcase

`showcase/` is a project with most of what the engine can do, to open in
the editor (Projects > Open) and press Play. Hints at the bottom of the
screen tell what each place shows; Esc opens the pause menu with a way back
to the main menu; the texts follow the game language (English or Russian).

- **Menu**: a canvas with Play and Quit buttons (`MenuActions`).
- **Village**: a player with a third person camera, walking, running,
  jumping and a health bar with a red flash on damage; coins to collect
  (`Pickup`, a counter on the HUD); a campfire of animated flames, lit smoke
  and embers with a warm light; lava that burns; crates from one prefab; a
  platform that lifts you to a checkpoint; a fall that brings you back; a
  hut where the view switches to first person and a yard seen from above;
  portals with sparks, a glow and a fade to the cave and the workshop.
- **Workshop**: crates and barrels to carry (E) and throw (left mouse
  button); a rope with a lantern and a chain bridge made by the chain
  builder, under a security camera; a gate on a hinge, a portcullis on a
  slider lifted by a lever, a lamp on a cone joint, a turnstile driven by a
  motor, a tower of glued crates that breaks under a hit, a crate on a
  spring; cylinder and convex colliders; a snake (`PhysicsChain`) that
  crawls by muscles; an ice slope and bouncy balls (physics materials); a
  spotlight.
- **Cave**: an overcast evening with rain that splashes on the rocks, a
  torch, a searchlight and a pond whose waves and ripples come from its
  own shader (`shaders/Water.yshader`).

The behaviour of the zones, portals and HUD lives in the project's scripts
(`scripts/`). The scenes are written by the generator in
`tests/test_showcase.cpp` (the skipped test `Showcase: regenerate`), and the
other tests of that file play the project on every run: the portals, coins,
lava, camera zones, the workshop physics, the rain and the package of the
built game. So the example keeps working as the engine changes.
`Showcase: snapshots` (also skipped) renders the levels into PNG files. The
flame sprite sheet and the pond grid are drawn by `tools/showcase_assets.py`.
