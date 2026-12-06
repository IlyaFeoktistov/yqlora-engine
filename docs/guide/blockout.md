# Blockout

[Русская версия](blockout.ru.md)

A level of grey blocks before there is any art: walls, floors, ramps and
stairs are drawn with the mouse in the scene view, covered with a grid
that shows metres, and collide at once. A blockout is played, saved, put
into prefabs and later replaced with models piece by piece. How it works
inside is in the [blockout architecture](../architecture/blockout.md).

## 1. The first block

1. Right-click in the scene tree: **Create > Blockout > Box**. A 1 m box
   appears where the scene view looks, with a collider and a grid
   material.
2. Change `size` of the `BlockoutShape` in the inspector: the mesh is
   rebuilt at once, the faces stay clean, and a cell of the grid is still
   a metre.
3. Press Play: a character bumps into the block, bodies rest on it.

Other kinds come from the same menu or the `kind` field: a ramp, a wedge,
stairs, a cylinder, an arch, a wall with an opening, a wall along points.
For stairs `stepHeight()` is the height of a step: a character climbs
steps lower than its `stepHeight`.

## 2. Drawing blocks

1. Under the manipulator toolbar in the scene view press the **Block**
   button.
2. Press on the floor and drag: that is the base; release and move the
   mouse: that is the height; click: the block is done.
3. With snapping on (the magnet button) the corners and the height land on
   the grid. A block can be drawn on a wall or a slope too, with its base
   on their plane.
4. Escape cancels the drawing, a second Escape turns the tool off.

## 3. Walls and rooms

1. The **Wall** button: clicks put points on the floor.
2. Enter or a double click finishes the wall; a click on the first point
   closes the room. The corners are mitred, there are no gaps.
3. Select the wall: its points move with their own handles; in the
   inspector - `height`, `thickness`, `closed`.

A door or a window in a wall is the **Doorway** kind: `openingSize` is the
size of the opening, `openingOffset` is where its middle is across the
wall and how high its bottom is (0 is a door down to the floor).

## 4. Handles and extruding

1. Select a box, a ramp, a wedge or stairs: handles appear on the faces.
2. Drag a handle: that face moves, the opposite one stays. Alt moves both.
3. With **Shift** a new box grows out of the face as long as the drag,
   flush with the old one and with its material: that is how corridors
   and rooms are pulled out.

Every action is one undo step.

## 5. Colours with meaning

The built-in materials `Blockout Grey`, `Dark`, `Floor`, `Wall`, `Orange`,
`Green`, `Blue`, `Red` help read a level: where to walk, what is an
obstacle, what is interactive, where it is dangerous. Drop a material from
Files onto a block in the scene view: it goes onto that block, and the
next shapes are drawn with it.

In the inspector of a material of the `Blockout` shader: `cellSize` is the
side of a cell, `lineWidth`, `subdivisions` are thin lines inside a cell,
`projection`: **World** - the cells of neighbouring blocks line up,
**UV** - the grid moves with the block. For your own materials and models
there are the `Grid 1m` and `Grid 1m Dark` textures.

## 6. Saving as a model

Select blocks, right-click - **Save as model...**: a `.gltf` with its
`.bin` appears next to the scene, a node per shape, with the colours of
the materials. An artist takes it into a modelling program as the base of
the real level, and the file comes back into the project as a usual model.

## 7. From code

Every field of `BlockoutShape` is set from code, and the mesh and the
collisions follow at once: a level from code (a maze, rooms) is built of
the same shapes. Your own meshes from code are `addRuntimeMesh` and
`MeshRenderer::setRuntimeMesh`.
