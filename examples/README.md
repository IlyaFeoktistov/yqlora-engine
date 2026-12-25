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

- **Menu**: a canvas with Play and Quit buttons (`MenuActions`) and music
  on the Music bus.
- **Village**: a player with a third person camera, walking, running,
  jumping and a health bar with a red flash on damage; coins to collect
  (`Pickup`, a counter on the HUD, a ring); a campfire of animated flames, lit smoke
  and embers with a warm light that flickers and moves the
  shadows, crackling; lava that burns; crates from one prefab; a
  platform that lifts you to a checkpoint; a fall that brings you back; a
  hut where the view switches to first person and a yard seen from above;
  portals with sparks, a glow and a fade to the cave, the workshop and the
  sound glade. Footsteps sound by surface and crates by the strength of a
  hit in every scene.
- **Workshop**: crates and barrels to carry (E) and throw (left mouse
  button); a rope with a lantern and a chain bridge made by the chain
  builder, under a security camera; a gate on a hinge, a portcullis on a
  slider lifted by a lever, a lamp on a cone joint, a turnstile driven by a
  motor, a tower of glued crates that breaks under a hit, a crate on a
  spring; cylinder and convex colliders; a snake (`PhysicsChain`) that
  crawls by muscles; an ice slope and bouncy balls (physics materials); a
  spotlight.
- **Cave**: an overcast evening with rain that splashes on the rocks, a
  torch whose light flickers and moves the shadows, a searchlight, the
  sound of the rain all around and a storm far away whose thunder comes
  after the flash.
- **Sound glade**: a forest bed of wind and birds and a stream with a soft
  edge; paths of planks and stone for footsteps; crates to push; a source
  to walk around, a speaker with a cone, a humming ball flying in a circle
  (doppler); a
  radio behind a wooden, a stone and a glass wall; a wooden house with a
  radio and a clock covering the forest; a stone cave with an echo zone, a
  clap on E, dripping water and a bell in a side tunnel heard through the
  opening over baked probes; a pool (waves from its own shader
  `shaders/Water.yshader`) where everything is muffled under water; a ring of 40 tones over the voice limit. Headphones are best; the
  pause menu has the volumes, headphones and "Sound of places".

The behaviour of the zones, portals and HUD lives in the project's scripts
(`scripts/`). The scenes are written by the generator in
`tests/test_showcase.cpp` (the skipped test `Showcase: regenerate`), and the
other tests of that file play the project on every run: the portals, coins,
lava, camera zones, the workshop physics, the rain, the sounds of the
glade and the package of the built game. So the example keeps working as the engine changes.
`Showcase: snapshots` (also skipped) renders the levels into PNG files. The
flame sprite sheet and the pond grid are drawn by `tools/showcase_assets.py`,
the sounds are made by `tools/generate_showcase_sounds.py`.
