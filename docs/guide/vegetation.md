# A forest and a meadow

[Русская версия](vegetation.ru.md)

Vegetation comes in two kinds. Details (grass, flowers, small stones) grow
on a terrain by a density map: there are so many of them that keeping
every blade is pointless, they come up around the camera and melt away in
the distance. Instances (trees, bushes, rocks, logs) are placed one by one
and kept as a list in a foliage file: each has its own place, turn and
scale, and trees have trunks you cannot walk through. Both are drawn as
instances by mesh and material, not as nodes, so thousands of trees are
cheap. How it works inside is in the
[architecture of the terrain](../architecture/terrain.md).

## 1. Grass and flowers

1. Select the `.yterrain` file in Files and add detail kinds to `details`
   (at most 16), then "Apply". A kind has `mesh` and `material` - a tuft
   of grass, a flower or a pebble; `density` - how many per square metre
   where the density map is full; `width` and `height` - the spread of
   the scale across and along the mesh; `tintFrom` and `tintTo` - the
   tints each one picks between (a meadow does not look painted with one
   colour); `fadeStart` and `fadeEnd` - where details start to shrink and
   where they are gone; `castShadows` - shadows (low grass seldom needs
   them); `alignToNormal` - 0 stands straight up, 1 leans with the ground.
   `detailResolution` is how sharp the edge of a lawn or a path can be.
2. Select the terrain node: the Terrain panel has the tools "Plant
   details" and "Mow details". Choose a kind in the list and draw in the
   scene view as with paint: planting raises the density under the brush
   by its strength, mowing lowers it to nothing. One stroke is one undo
   step.
3. Planting keeps to the "Rules" as layer paint does: no grass on steep
   slopes, above the tree line or on the road.

## 2. Trees and bushes

1. Right-click in the scene tree: "Create > Foliage" (or the button
   "Create Foliage" in the Foliage panel). A `.yfoliage` file appears
   next to the scene, and the scene gets a node with `Foliage` at the
   origin of the world. The file can also be made in Files ("Create >
   Foliage") and dropped into `data` of a `Foliage` component.
2. Select the node: the Foliage panel shows the brush. Drop the prefab or
   model of a tree into the field "New kind" - the kind appears in the
   list. The models of the kind get the import setting "Impostor" at once
   (see below).
3. The tool "Paint" and the left mouse button in the scene view. The brush
   places instances on any surface under it - terrain, meshes, blockout
   shapes: rocks on a cliff, mushrooms on a log.
   - "Density" - how many instances of the kind the brush places per 100
     square metres. Holding the brush longer does not make it denser: it
     brings the count up to the density and stops, so a forest is painted
     evenly.
   - "Spacing" - instances are never closer to each other than this many
     metres.
   - "Scale" - every new instance takes its own between the two values.
   - "Random turn" - every one is turned its own way around the vertical.
   - "Along the surface" - an instance stands perpendicular to the surface
     instead of straight up (rocks on a slope, not trees).
   - "Limits": "By slope" - only on surfaces with a slope within its
     limits (no trees on cliffs), "By height" - only at world heights
     within its limits (no pines above the tree line).
4. "Erase" removes instances of the chosen kind under the brush, with
   "All kinds" - of any kind. `[` and `]` change the size of the brush,
   Esc turns it off. One stroke is one undo step, the file is saved at
   once.

## 3. Kinds and prefabs

Select the `.yfoliage` file in Files: the inspector shows the number of
instances and the kinds. A kind has `prefab` - a prefab or a model;
`castShadows` - shadows; `maxDistance` - instances are not drawn farther
than this many metres (0 - always drawn, an impostor far away); `lodBias`
- a shift of the level of detail. A removed kind takes its instances away,
the others keep their kinds.

Of the prefab of its kind an instance takes only the meshes and the
colliders. Scripts and other components do not run on an instance: a tree
with behaviour is placed as a node. A handy tree prefab is the model and a
capsule collider on the trunk: you cannot walk through the trunk, while
the crown and bushes without colliders let you through. All trunks of one
32 x 32 m cell are one static body, so ten thousand trees are a few
hundred bodies.

## 4. Far trees

- Levels of detail: a model simplifies itself on import (the import
  setting "Levels of detail", see [importing a model](import-model.md)), a
  far tree is drawn with fewer triangles.
- Impostor: the check box "Impostor" in the import settings of a model.
  The editor bakes a picture of the tree from many sides by itself and
  draws it instead of the mesh far away - lit like the model and with a
  shadow. "Frames per side" and "Frame size" trade detail for memory,
  "Threshold" is the share of the screen height below which the picture
  is drawn; for trees on the ground shots from above and the sides are
  enough. The impostor file lies next to the model, moves and is deleted
  with it and goes into the built game.

## 5. From code

A punch fells the tree it hits:

```cpp
#pragma once

#include <yqlora/foliage/Foliage.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/Script.hpp>

class Lumberjack : public yqlora::Script {
public:
    YQLORA_SCRIPT(Lumberjack)

    float reach = 1.5f;  // metres

    YQLORA_FIELDS(field("reach", &Lumberjack::reach).range(0.5f, 5.0f))

    void onUpdate(float /*deltaSeconds*/) override
    {
        if (!input().wasActionPressed("Fire")) {
            return;
        }
        const yqlora::Vec3 chest = node3D().worldPosition() + yqlora::Vec3(0.0f, 1.3f, 0.0f);
        const auto hit = physics().raycast(chest, node3D().worldForward(), reach, {.ignore = {node().id()}});
        yqlora::Node* struck = hit ? scene().find(hit->node) : nullptr;
        auto* foliage = struck ? struck->getComponent<yqlora::Foliage>() : nullptr;
        if (const auto tree = foliage ? foliage->instanceAt(*hit) : std::nullopt) {
            foliage->remove(*tree);
        }
    }
};
```

A felled tree is gone from the next frame together with its trunk. Changes
from code change the vegetation of the running game, the file is not
written.

- `instances()` - the instances now: place, turn, scale and kind.
- `add(instance)` - plant an instance, returns its index.
- `remove(index)` - remove one; the indices after it shift.
- `removeInRadius(point, radius, kind)` - clear a circle (an explosion, a
  way for a road); with `kind` - only that kind, bushes around stay.
- `instanceAt(hit)` - the index of the instance a ray or a shape hit.
- On the terrain `setDetailDensity(kind, region, densities)` with
  `detailRegionAround(x, z, radius)` - mown or burnt grass.

## 6. In the showcase

Grass and flowers grow all over the world of the showcase except the roads
and the floors of the quarters, and between the quarters stand groves of
pines and oaks and bushes at the edge of the flat ground - all in one
foliage file. The quarter "Forest" beyond the train ring in the west is a
clearing with a forest edge: grass is seen up close, impostors on the far
slopes, and a punch (left mouse button) fells the trees at the edge.
