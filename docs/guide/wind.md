# Wind

[Русская версия](wind.ru.md)

One wind for the whole scene: grass, bushes, trees, smoke and the game read
one field. Here: an even wind with gusts over a meadow, grass and trees
swaying in it, a blast that blows everything around, smoke going with the
wind and a storm from a script. How the wind works inside is in the
[wind architecture](../architecture/wind.md).

## 1. Wind over the whole scene

1. Add a `Node3D` node to the scene, name it `Wind` and add the
   **Wind Zone** component to it (the "Effects" section).
2. The default shape is `Global`: the wind blows everywhere. Turn the node:
   the wind blows along its `-Z` axis, and the gizmo shows an arrow as long
   as the speed.
3. `speed` 4 m/s is a light wind, 10 a strong one, 20 a storm.
4. In the "Gizmos" menu of the scene view turn on "Wind": arrows of the
   field appear around the camera, and edits of the zone show on them at
   once.

Without zones there is no wind: everything stands still.

## 2. Gusts and turbulence

- `gustStrength` 0.6 makes a gust at its peak 1.6 times the wind,
  `gustFrequency` is how many gusts a minute, `gustScale` the width of a
  gust across the wind. A gust travels downwind: grass lies down in a
  wave, tree after tree, not all at once.
- `turbulence` 0.3 makes the direction wander by a third of the speed,
  `turbulenceScale` is the size of the eddies in metres. The eddies drift
  with the wind.
- `seed` changes the pattern of gusts and eddies with the same settings.

## 3. Grass, bushes and trees

Any mesh with the standard shader sways: its material has the
**Wind Flexibility** field (`windFlexibility`).

1. Grass is 1 (at 3 m/s it leans about 14 degrees and flutters), bushes
   about 0.3, trees 0.05-0.1. 0 stands still.
2. A mesh bends from its origin: the top more than the bottom. The origin
   of a blade, a bush and a tree should be at the ground.
3. This works for terrain details, for foliage (`Foliage`) and for single
   meshes alike: each instance bends from its own root.
4. Shadows sway together with the plants, and anti-aliasing sees the
   motion and does not smear it.

The "Animate materials" button of the scene view stops the time of the
edited scene: grass freezes for screenshots and comparing.

## 4. Local wind: a blast and a draught

- **A blast.** A zone with the `Sphere` shape, `radius` 6,
  `blendDistance` 4 and the `radial` flag blows away from the centre in
  every direction. Turn it on at the moment of the explosion and off half
  a second later: the grass around lies down in a ring. A negative speed
  pulls toward the centre (a vortex).
- **A draught.** A `Box` zone in a doorway blows along its axis. Zones add
  up: inside the box its own wind is added to the common one.

## 5. Smoke with the wind

In a particle effect add the **Wind** module (`Wind`): it pulls the
velocity of a particle toward the wind at its point. `influence` 1 is
light smoke that catches up with the wind in about a second; 0.2 heavy
sparks that drift slowly; 0 the wind does not act.

## 6. Wind from a script

```cpp
// A storm: the global zone gathers strength over a minute.
void Storm::onUpdate(float delta)
{
    m_zone->speed = std::min(m_zone->speed + delta * 0.3f, 20.0f);
}

// A sail: pushes the boat by the wind at its point.
void Sail::onFixedUpdate(float)
{
    const Vec3 push = wind().velocityAt(node3D().worldPosition());
    m_body->addForce(push * m_area);
}
```

Wind on a crate or a character is a rule of the game: the engine does not
blow them away, the game reads `velocityAt` and decides itself.
