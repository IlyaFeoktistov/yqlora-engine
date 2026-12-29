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
- **World**: one large level on one terrain under one sky, walked on
  foot, with a sign at the entrance of every quarter. Footsteps sound by
  surface and crates by the strength of a hit everywhere.
  - **Village** in the middle: a player with a third person camera,
    walking, running, jumping and a health bar with a red flash on damage;
    coins to collect (`Pickup`, a counter on the HUD, a ring); a campfire of
    animated flames, lit smoke and embers with a warm flickering light;
    lava that burns; crates from one prefab; a platform that lifts you to a
    checkpoint; a fall that brings you back; a hut where the view switches
    to first person and a yard seen from above; portals to the rainy
    sunset and the sound glade.
  - **Workshop** (west): crates and barrels to carry (E) and throw (left
    mouse button); a rope with a lantern and a chain bridge under a
    security camera; a gate on a hinge, a portcullis lifted by a lever, a
    turnstile on a motor, a tower of glued crates that breaks, a crate on a
    spring; a snake (`PhysicsChain`) crawling by muscles; an ice slope and
    bouncy balls; a boxing ring with first person arms and a ring with a
    fighter that punches back and falls as a ragdoll.
  - **Paths** (east): characters walk a baked navigation map, pass in a
    corridor, climb a ladder, keep off a costly swamp; a crate to put in
    their way; a corner walked by a click; a portal to the strategy room.
  - **Gallery of looks** (north): booths, each with its own post
    processing volume: occlusion, depth of field, toon, retro, noir, fog,
    bounced light.
  - **Rails** (north-west): a fence of prefabs along a spline, a camera on
    a dolly track, sparks along a wire, a train on a closed spline.
  - **Shooting range** (north-east): first person shots leave bullet holes
    (decals) on targets and crates, a paint cannon splashes a wall, a
    puddle decal; the gun works only here.
  - **Animation yard** (south-west): a row of dummies playing every
    animation, a door, a lift and a lamp animated by files, stairs with
    feet on the steps, look and reach IK, ragdolls with muscles.
  - **Guard yard** (south-east): stealth past guards that see, hear a
    thrown stone and chase; dummies that follow a carrot in your hands.
  - **Hills** (south): the terrain under the whole world shows itself:
    a hill cut into terraces, a peak cut by water erosion with snow on top,
    scree under a cliff, layers by slope and height, a cave of blockout
    shapes under a hill with a hole cut by its meshes.
- **Rainy sunset**: an overcast evening with rain that splashes on the
  rocks, a torch, a searchlight, rain all around and a storm far away
  whose thunder comes after the flash.
- **Sound glade**: a forest bed of wind and birds and a stream; paths of
  planks and stone; a source to walk around, a speaker with a cone, a
  humming ball (doppler); a radio behind wooden, stone and glass walls; a
  house with a radio and a clock; a cave with an echo, a bell in a side
  tunnel heard over baked probes; a pool where everything is muffled under
  water; a ring of 40 tones over the voice limit. Headphones are best.
- **Strategy**: a view from above, a frame selects units and the right
  mouse button sends them through a maze and up a tower.

Separate levels are only those where the whole surrounding or the control
changes; back from them you stand by their portal.

The behaviour of the zones, portals and HUD lives in the project's scripts
(`scripts/`). The scenes are written by the generator in
`tests/test_showcase.cpp` (the skipped test `Showcase: regenerate`), and the
other tests of that file play the project on every run: the portals, coins,
lava, camera zones, the workshop physics, the rain, the sounds of the
glade and the package of the built game. So the example keeps working as the engine changes.
`Showcase: snapshots` (also skipped) renders the levels into PNG files. The
flame sprite sheet and the pond grid are drawn by `tools/showcase_assets.py`,
the sounds are made by `tools/generate_showcase_sounds.py`.
