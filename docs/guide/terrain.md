# A valley with a cave

[Русская версия](terrain.ru.md)

A terrain is the ground of an open world from a height map: hills, valleys
and cliffs, layers of ground (grass, sand, rock) and holes for cave
entrances. Near the camera its grid is fine, farther away coarser, with no
gaps or jumps. How it works inside is in the
[architecture of the terrain](../architecture/terrain.md).

## 1. The ground

1. Right-click in the scene tree: "Create > Terrain" (or the button "Create
   terrain" in the Terrain panel). A `.yterrain` file appears next to the
   scene, and the scene gets a node with `Terrain` and `TerrainCollider`,
   its middle where the scene view looks. The node is the corner of the
   terrain, its sides go along +X and +Z.
2. Select the `.yterrain` file in Files. The inspector shows its settings:
   `size` - the side of the square in metres, `resolution` - cells of the
   height grid per side (the step of the relief is the size divided by
   this number), `weightResolution` - how sharp the borders of the layers
   can be, `minHeight` and `maxHeight` - the range of heights. A new grid
   recomputes all the maps, so the edits wait for the button "Apply"; the
   relief and the layers stay.
3. The `Terrain` on the node has `lodDistance` - up to what distance the
   grid is the finest (every next level is twice coarser and reaches twice
   farther), `lodError` - by how many screen pixels the shape of the
   distant ground may stray from the full grid (coarse levels do not come
   closer than that shows: less is more exact but more triangles), and
   `castShadows` - hills shade the valleys.

A terrain can also be made right in Files: "Create > Terrain", then drop
the file into `data` of a `Terrain` component.

## 2. Layers of ground

1. In Files: "Create > Terrain Layer". A layer has `albedo` - the colour of
   the ground, `normal` - the small bumps, `mask` - a packed map (red -
   occlusion, green - roughness, blue - height), `tiling` - how many metres
   one repeat of the textures covers, `triplanar` - textures from three
   sides so that they do not stretch down a cliff, `physicsMaterial` - how
   the ground slides and sounds.
2. In the inspector of the `.yterrain` add the layers to `layers` and press
   "Apply". Without layers the ground is white; the first layer covers all
   of it, the others are empty so far; there are at most eight layers.
3. How the layers meet is up to the terrain material (`material` of the
   `Terrain`, empty - the built-in one): "Height blend" 0 - stones stick
   out of the sand sharply by the blue channel of the mask, 1 - the layers
   blend smoothly by their weights; "Normal strength" - how visible the
   bumps are. An own material is "Create > Terrain Material" in Files, an
   own shader is "Create > Terrain Shader".

## 3. Sculpting

1. Select the terrain node: the Terrain panel shows the tools. A click on
   a tool turns the brushes on, a click on it again or Esc turns them off.
2. The left mouse button in the scene view draws with the brush, the
   circle of the brush lies on the ground. `[` and `]` change the size.
   One stroke is one undo step, and the `.yterrain` file is saved at once.
3. The brush has "Size" - the radius in metres, "Strength" - how fast it
   works, "Falloff" - the share of the radius where it fades smoothly (0 -
   a sharp edge).
4. The sculpting tools:
   - "Raise" and "Lower" - hills and hollows, faster in the middle of the
     brush.
   - "Smooth" - takes the bumps away.
   - "Flatten" - holds the height under the start of the stroke: a ground
     for a house, the bed of a road along a slope.
   - "Set height" - pulls the ground to the "Height" of the panel.
   - "Terrace" - steps of "Step height"; "Flat share" - what part of a step
     stays a flat ground.
   - "Scree" - the ground slides off slopes steeper than the "Angle of
     repose" (loose sand - about 30 degrees, gravel - about 40): scree at
     the feet of cliffs.
   - "Water erosion" - rain drops run down the slopes and carry the ground
     to the hollows: gullies, ridges and deposits in the valleys. A drawn
     mountain looks a thousand years old after a couple of strokes.
   - "Noise" - raises and lowers the ground by a noise file (.ynoise):
     rolling hills and bumps in a few strokes, without seams between
     strokes (see [noise](noise.md)).
5. "Stamp" - a mask texture: the brush works by its red channel over a
   square with the side of two radii (a crater, a rock, a cave mouth).
   "Stamp rotation" turns it around the vertical, the square is seen in the
   scene view.

## 4. Painting

1. The tool "Paint layer", in "Layer" - what to paint: grass, sand, rock.
   The other layers give their weight to it.
2. "Rules" keep the paint out of where it does not belong: "By slope" -
   only on slopes with a tilt within its limits (rock on cliffs, grass on
   gentle ground), "By height" - only at heights within its limits (snow on
   the tops, sand by the water), "Not over" - not over the chosen layer
   (grass does not creep onto the road). Past a limit the paint fades
   smoothly instead of being cut off. With a wide brush and the rules a
   whole mountain is painted in one pass.

## 5. A cave

A terrain is a height field: there is one height above every point, so it
cannot hang over itself. A cave is a hole in the terrain plus the cave
itself made of meshes under it: a model or shapes of the
[blockout](blockout.md).

1. Build the cave from meshes so that its mouth passes through the ground.
2. Select these nodes and press "Cut by meshes" in the section "Holes by
   mesh" of the Terrain panel: the hole appears exactly where the meshes
   pass through the ground, on every terrain under them. "Margin" widens it
   by that many metres.
3. "Fill under meshes" undoes the cut. A mesh moved later does not move
   the hole: fill it and cut again.
4. The brushes "Cut holes" and "Fill holes" edit holes by hand, with a
   stamp - a mouth of any shape.

A hole has neither ground nor collision, but the heights under it are
kept: a filled hole gives back the same ground.

## 6. Maps from other programs

In the inspector of the `.yterrain`, the section "Maps":

- "Load heights..." - PNG 16 or 8 bit, RAW or R16 (black is the low end of
  the range of heights, white is the high one); "Save heights..." - PNG 16
  bit, with the extension `.raw` or `.r16` - bare 16-bit numbers.
- Every layer has "Load" and "Save" - its weight as an 8-bit PNG: white -
  only this layer, black - none of it.

The top of the picture is the +Z side of the terrain, a picture of another
size is stretched over the grid. Loading is one undo step.

## 7. Several terrains

A large world is put together from terrains side by side, edge to edge.
The brush edits all the terrains under it and matches their shared edge,
so the seam is not seen, and a stroke over the edge is undone in one step.

## 8. Steps and marks

- `TerrainCollider` gives every cell the physics material of the layer
  with the largest weight: they slide on ice and walk on sand. "Footstep
  sounds" and "Impact sound" pick their sound by that material without
  code.
- A hit on the ground names the layer: `Collision::otherTerrainLayer`, for
  a ray `RaycastHit::terrainLayer`.
- [Decals](decals.md) lie on a terrain just like on meshes: puddles, ruts,
  marks of explosions.

## 9. In the showcase

The whole world of the showcase stands on one terrain: flat under the
quarters and the roads, hills between them, mountains with snow at the
edge. The quarter "Hills" south of the village shows the brushes: a
terraced hill, a peak cut by water, scree under a cliff, layers by the
rules and a cave of blockout shapes under a hill.

## 10. From code

A shot into the ground leaves a crater:

```cpp
#pragma once

#include <yqlora/input/Input.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/Script.hpp>
#include <yqlora/terrain/Terrain.hpp>

#include <algorithm>
#include <vector>

class Mortar : public yqlora::Script {
public:
    YQLORA_SCRIPT(Mortar)

    float radius = 3.0f;  // metres
    float depth = 1.0f;

    YQLORA_FIELDS(
        field("radius", &Mortar::radius).range(0.5f, 20.0f),
        field("depth", &Mortar::depth).range(0.1f, 10.0f)
    )

    void onUpdate(float /*deltaSeconds*/) override
    {
        if (!input().wasActionPressed("Fire")) {
            return;
        }
        const yqlora::Node3D& camera = node3D();
        const auto hit = physics().raycast(camera.worldPosition(), camera.worldForward(), kRange);
        if (!hit || hit->terrainLayer == yqlora::kNoTerrainLayer) {
            return;
        }
        yqlora::Node* ground = scene().find(hit->node);
        auto* terrain = ground ? ground->getComponent<yqlora::Terrain>() : nullptr;
        const auto region = terrain ? terrain->heightRegionAround(hit->point.x, hit->point.z, radius) : std::nullopt;
        if (!region) {
            return;
        }
        // Every sample under the crater goes down: by depth in the middle,
        // smoothly to nothing at the edge.
        std::vector<float> heights;
        for (int z = region->z; z < region->z + region->height; ++z) {
            for (int x = region->x; x < region->x + region->width; ++x) {
                const yqlora::Vec3 at = *terrain->heightSamplePosition(x, z);
                const float distance = glm::length(yqlora::Vec2(at.x - hit->point.x, at.z - hit->point.z));
                const float t = std::min(distance / radius, 1.0f);
                heights.push_back(at.y - depth * (1.0f - t * t));
            }
        }
        terrain->setHeights(*region, heights);
    }

private:
    static constexpr float kRange = 200.0f;
};
```

The crater is seen at once and things roll over it at once: an edit from
code reaches both the picture and the collision in the same frame. It is
not written to the file - it is the ground of the running game, not of the
level.

- `heightAt(x, z)`, `normalAt(x, z)` - the height and the normal of the
  ground under a world point (to put an object on the ground), `holeAt` -
  whether the point is in a hole.
- `layerWeightsAt(x, z)` - the weights of all the layers under the point,
  `layerAt(x, z)` - the layer with the largest weight: what the ground
  under a foot is made of.
- `raycast(origin, direction, maxDistance)` - a ray over the ground
  without physics.
- `heightRegionAround(x, z, radius)` and `weightRegionAround` - the
  samples of the height grid or the texels of the weight maps around a
  point, `heightSamplePosition(x, z)` and `weightTexelPosition(x, z)` -
  where each of them is in the world.
- `setHeights(region, heights)`, `setLayerWeights(layer, region, weights)`
  (burnt grass, a trodden path), `setHoles(region, holes)` (a dig).
