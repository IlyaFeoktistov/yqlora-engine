"""Манекен для краш-тестов витрины (examples/showcase/models/Dummy.glb).

Части-капсулы (таз, живот, грудь, шея, голова, руки, ноги, стопы) одним
мешем со скином: каждая часть целиком на своей кости. Чёрно-жёлтые метки
краш-манекена на голове и бёдрах. Анимации ключами: Idle, Walk, Run,
Crouch, CrouchWalk, Jump, Wave, Guard, Punch, Hit. Всё строится с нуля, без чужих файлов,
поэтому манекен пересобирается и меняется как код.

Скрипт для Blender (проверен на 5.3):

    blender -b --factory-startup --python tools/make_dummy.py -- [файл.glb]

Манекен смотрит на +Y Blender: экспорт glTF переводит её в -Z, а -Z у
движка - вперёд (math::kWorldForward).
"""

import math
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

FPS = 30
DEFAULT_OUTPUT = Path(__file__).resolve().parent.parent / "examples" / "showcase" / "models" / "Dummy.glb"

YELLOW = (1.0, 0.72, 0.05, 1.0)
BLACK = (0.02, 0.02, 0.02, 1.0)
# Шероховатость пластика манекена.
ROUGHNESS = 0.55

# Кости: имя, голова, хвост, родитель. Персонаж смотрит на +Y, его правая
# сторона - +X.
BONES = [
    ("Hips", (0, 0, 0.95), (0, 0, 1.05), None),
    ("Spine", (0, 0, 1.05), (0, 0, 1.3), "Hips"),
    ("Chest", (0, 0, 1.3), (0, 0, 1.48), "Spine"),
    ("Neck", (0, 0, 1.48), (0, 0, 1.56), "Chest"),
    ("Head", (0, 0, 1.56), (0, 0, 1.8), "Neck"),
]
for side, sign in (("R", 1), ("L", -1)):
    BONES += [
        (f"UpperArm.{side}", (0.2 * sign, 0, 1.44), (0.24 * sign, 0, 1.16), "Chest"),
        (f"LowerArm.{side}", (0.24 * sign, 0, 1.16), (0.26 * sign, 0, 0.9), f"UpperArm.{side}"),
        (f"Hand.{side}", (0.26 * sign, 0, 0.9), (0.27 * sign, 0, 0.78), f"LowerArm.{side}"),
        (f"Thigh.{side}", (0.1 * sign, 0, 0.92), (0.1 * sign, 0, 0.5), "Hips"),
        (f"Shin.{side}", (0.1 * sign, 0, 0.5), (0.1 * sign, 0, 0.1), f"Thigh.{side}"),
        (f"Foot.{side}", (0.1 * sign, 0, 0.1), (0.1 * sign, 0.16, 0.03), f"Shin.{side}"),
    ]

# Части: кость, начало, конец, радиус капсулы.
PARTS = [
    ("Hips", (-0.12, 0, 0.95), (0.12, 0, 0.95), 0.11),
    ("Spine", (0, 0, 1.08), (0, 0, 1.24), 0.12),
    ("Chest", (-0.12, 0, 1.38), (0.12, 0, 1.38), 0.14),
    ("Neck", (0, 0, 1.47), (0, 0, 1.57), 0.05),
    ("Head", (0, 0.01, 1.63), (0, 0.01, 1.72), 0.11),
]
for side, sign in (("R", 1), ("L", -1)):
    PARTS += [
        (f"UpperArm.{side}", (0.2 * sign, 0, 1.41), (0.24 * sign, 0, 1.18), 0.055),
        (f"LowerArm.{side}", (0.24 * sign, 0, 1.14), (0.26 * sign, 0, 0.92), 0.047),
        (f"Hand.{side}", (0.26 * sign, 0, 0.88), (0.27 * sign, 0, 0.8), 0.045),
        (f"Thigh.{side}", (0.1 * sign, 0, 0.88), (0.1 * sign, 0, 0.54), 0.08),
        (f"Shin.{side}", (0.1 * sign, 0, 0.47), (0.1 * sign, 0, 0.14), 0.065),
        (f"Foot.{side}", (0.1 * sign, -0.03, 0.045), (0.1 * sign, 0.15, 0.045), 0.045),
    ]

# Метки: кость, центр, ось (наружу), радиус.
MARKS = [
    ("Head", (0.112, 0.01, 1.675), (1, 0, 0), 0.045),
    ("Head", (-0.112, 0.01, 1.675), (-1, 0, 0), 0.045),
    ("Hips", (0.232, 0, 0.95), (1, 0, 0), 0.05),
    ("Hips", (-0.232, 0, 0.95), (-1, 0, 0), 0.05),
]
MARK_SEGMENTS = 32


def clear_scene():
    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj, do_unlink=True)


def material(name, color):
    result = bpy.data.materials.new(name)
    result.use_nodes = True
    shader = result.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = color
    shader.inputs["Roughness"].default_value = ROUGHNESS
    return result


def align_z(direction):
    """Поворот, который ведёт ось Z в direction."""
    return Vector((0, 0, 1)).rotation_difference(direction.normalized()).to_matrix().to_4x4()


def capsule(name, start, end, radius, bone, material_name="DummyYellow"):
    """Капсула от start до end: сфера, разрезанная по экватору и раздвинутая."""
    start, end = Vector(start), Vector(end)
    axis = end - start
    mesh = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=20, v_segments=14, radius=radius)
    half = axis.length / 2
    for vertex in bm.verts:
        vertex.co.z += half if vertex.co.z > 0 else -half
    bm.transform(Matrix.Translation((start + end) / 2) @ align_z(axis))
    for face in bm.faces:
        face.smooth = True
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(bpy.data.materials[material_name])
    obj.vertex_groups.new(name=bone).add(list(range(len(mesh.vertices))), 1.0, "REPLACE")
    return obj


def mark(name, center, outward, radius, bone):
    """Круг из четырёх четвертей, чёрных и жёлтых через одну, лицом наружу."""
    center, outward = Vector(center), Vector(outward)
    mesh = bpy.data.meshes.new(name)
    bm = bmesh.new()
    middle = bm.verts.new((0, 0, 0))
    rim = [
        bm.verts.new((radius * math.cos(a), radius * math.sin(a), 0))
        for a in (2 * math.pi * i / MARK_SEGMENTS for i in range(MARK_SEGMENTS))
    ]
    quarter = MARK_SEGMENTS // 4
    for i in range(MARK_SEGMENTS):
        face = bm.faces.new((middle, rim[i], rim[(i + 1) % MARK_SEGMENTS]))
        face.material_index = (i // quarter) % 2
    bm.transform(Matrix.Translation(center) @ align_z(outward))
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(bpy.data.materials["DummyYellow"])
    obj.data.materials.append(bpy.data.materials["DummyBlack"])
    obj.vertex_groups.new(name=bone).add(list(range(len(mesh.vertices))), 1.0, "REPLACE")
    return obj


def build_armature():
    data = bpy.data.armatures.new("DummyRig")
    rig = bpy.data.objects.new("Dummy", data)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for name, head, tail, parent in BONES:
        bone = data.edit_bones.new(name)
        bone.head = head
        bone.tail = tail
        if parent:
            bone.parent = data.edit_bones[parent]
            bone.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    return rig


def build_body(rig):
    material("DummyYellow", YELLOW)
    material("DummyBlack", BLACK)
    parts = [capsule(f"Part.{i}", start, end, radius, bone) for i, (bone, start, end, radius) in enumerate(PARTS)]
    parts += [mark(f"Mark.{i}", center, axis, radius, bone) for i, (bone, center, axis, radius) in enumerate(MARKS)]
    bpy.ops.object.select_all(action="DESELECT")
    for part in parts:
        part.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    body = bpy.context.view_layer.objects.active
    body.name = "DummyBody"
    body.data.name = "DummyBody"
    body.parent = rig
    modifier = body.modifiers.new("Armature", "ARMATURE")
    modifier.object = rig
    return body


# Ключи анимаций: поза в кадре - повороты костей в градусах (X, Y, Z
# локальных осей кости) и сдвиг таза в осях персонажа (Z - вверх). Кости,
# которых нет в позе, стоят в позе привязки.
#
# Оси кости: Y - вдоль кости, у кости вниз (ноги, руки) Z смотрит вперёд,
# у кости вверх (спина, шея) - назад, у стопы - вверх. Поэтому плюс по X
# ведёт бедро и плечо вперёд, а спину - назад; плюс по Z отводит правую
# руку к левому боку.
def pose(rig, frame, rotations, hips=(0, 0, 0)):
    for bone in rig.pose.bones:
        angles = rotations.get(bone.name, (0, 0, 0))
        bone.rotation_mode = "XYZ"
        bone.rotation_euler = [math.radians(a) for a in angles]
        bone.keyframe_insert("rotation_euler", frame=frame)
    root = rig.pose.bones["Hips"]
    # location кости - в её осях, а таз смотрит вверх: сдвиг переводится.
    root.location = root.bone.matrix_local.to_3x3().inverted() @ Vector(hips)
    root.keyframe_insert("location", frame=frame)


def mirrored(rotations):
    """Та же поза зеркально: левое и правое меняются местами."""
    result = {}
    for name, (x, y, z) in rotations.items():
        if name.endswith(".R"):
            name = name[:-2] + ".L"
        elif name.endswith(".L"):
            name = name[:-2] + ".R"
        result[name] = (x, -y, -z)
    return result


def merged(*poses):
    result = {}
    for item in poses:
        for name, angles in item.items():
            base = result.get(name, (0, 0, 0))
            result[name] = tuple(a + b for a, b in zip(base, angles))
    return result


def stride(thigh, shin, foot, arm, forearm):
    """Шаг правой ногой вперёд: бедро вперёд, левое назад, руки наоборот."""
    return {
        "Thigh.R": (thigh, 0, 0),
        "Shin.R": (-shin * 0.3, 0, 0),
        "Thigh.L": (-thigh * 0.8, 0, 0),
        "Shin.L": (-shin, 0, 0),
        "Foot.L": (foot, 0, 0),
        "UpperArm.R": (-arm, 0, 0),
        "UpperArm.L": (arm, 0, 0),
        "LowerArm.R": (forearm, 0, 0),
        "LowerArm.L": (forearm, 0, 0),
    }


def idle_legs_bent():
    """Колени чуть согнуты: стойка бойца."""
    return {
        "Thigh.R": (15, 0, 0), "Thigh.L": (15, 0, 0),
        "Shin.R": (-25, 0, 0), "Shin.L": (-25, 0, 0),
        "Foot.R": (10, 0, 0), "Foot.L": (10, 0, 0),
    }


def cycle(rig, name, length, keys):
    """Анимация name длиной length кадров по ключам (кадр, повороты, таз)."""
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    rig.animation_data_create()
    rig.animation_data.action = action
    for frame, rotations, hips in keys:
        pose(rig, frame, rotations, hips)
    track = rig.animation_data.nla_tracks.new()
    track.name = name
    track.strips.new(name, 1, action)
    rig.animation_data.action = None
    return action


def animations(rig):
    # Шаг правой вперёд, затем правая опорная уходит назад, а левая
    # проносится вперёд с согнутым коленом (walk_pass - сгиб правой, поэтому
    # в середине первой половины - зеркально).
    walk = stride(25, 30, 10, 20, 15)
    walk_pass = {"Shin.R": (-40, 0, 0), "Thigh.R": (5, 0, 0), "LowerArm.R": (15, 0, 0), "LowerArm.L": (15, 0, 0)}
    cycle(rig, "Walk", 31, [
        (1, walk, (0, 0, -0.02)),
        (8, mirrored(walk_pass), (0, 0, 0.01)),
        (16, mirrored(walk), (0, 0, -0.02)),
        (23, walk_pass, (0, 0, 0.01)),
        (31, walk, (0, 0, -0.02)),
    ])
    run = merged(stride(45, 90, 20, 40, 70), {"Spine": (-12, 0, 0)})
    run_pass = merged({"Shin.R": (-100, 0, 0), "Thigh.R": (20, 0, 0)}, {"Spine": (-12, 0, 0), "LowerArm.R": (70, 0, 0), "LowerArm.L": (70, 0, 0)})
    cycle(rig, "Run", 21, [
        (1, run, (0, 0, -0.04)),
        (6, mirrored(run_pass), (0, 0, 0.03)),
        (11, mirrored(run), (0, 0, -0.04)),
        (16, run_pass, (0, 0, 0.03)),
        (21, run, (0, 0, -0.04)),
    ])
    idle = {"UpperArm.R": (0, 0, -3), "UpperArm.L": (0, 0, 3)}
    breathe = merged(idle, {"Chest": (2, 0, 0), "Neck": (-2, 0, 0)})
    cycle(rig, "Idle", 61, [(1, idle, (0, 0, 0)), (31, breathe, (0, 0, 0.005)), (61, idle, (0, 0, 0))])
    crouch = {
        "Thigh.R": (75, 0, 0), "Thigh.L": (75, 0, 0),
        "Shin.R": (-110, 0, 0), "Shin.L": (-110, 0, 0),
        "Foot.R": (35, 0, 0), "Foot.L": (35, 0, 0),
        "Spine": (-20, 0, 0), "UpperArm.R": (25, 0, 0), "UpperArm.L": (25, 0, 0),
        "LowerArm.R": (30, 0, 0), "LowerArm.L": (30, 0, 0),
    }
    low = (0, 0, -0.33)
    cycle(rig, "Crouch", 41, [(1, crouch, low), (21, merged(crouch, {"Chest": (3, 0, 0)}), low), (41, crouch, low)])
    sneak = merged(crouch, {"Thigh.R": (20, 0, 0), "Thigh.L": (-20, 0, 0), "UpperArm.R": (-10, 0, 0), "UpperArm.L": (10, 0, 0)})
    cycle(rig, "CrouchWalk", 37, [
        (1, sneak, low),
        (10, crouch, (0, 0, -0.31)),
        (19, mirrored(sneak), low),
        (28, crouch, (0, 0, -0.31)),
        (37, sneak, low),
    ])
    squat = {"Thigh.R": (50, 0, 0), "Thigh.L": (50, 0, 0), "Shin.R": (-80, 0, 0), "Shin.L": (-80, 0, 0), "Foot.R": (25, 0, 0), "Foot.L": (25, 0, 0), "Spine": (-15, 0, 0), "UpperArm.R": (-40, 0, 0), "UpperArm.L": (-40, 0, 0)}
    reach = {"UpperArm.R": (150, 0, 0), "UpperArm.L": (150, 0, 0), "Foot.R": (-20, 0, 0), "Foot.L": (-20, 0, 0)}
    tuck = {"Thigh.R": (45, 0, 0), "Thigh.L": (45, 0, 0), "Shin.R": (-70, 0, 0), "Shin.L": (-70, 0, 0), "UpperArm.R": (70, 0, 0), "UpperArm.L": (70, 0, 0), "LowerArm.R": (40, 0, 0), "LowerArm.L": (40, 0, 0)}
    cycle(rig, "Jump", 25, [
        (1, {}, (0, 0, 0)),
        (6, squat, (0, 0, -0.2)),
        (10, reach, (0, 0, 0.05)),
        (15, tuck, (0, 0, 0)),
        (20, squat, (0, 0, -0.18)),
        (25, {}, (0, 0, 0)),
    ])
    raised = {"UpperArm.R": (0, 0, -155), "LowerArm.R": (0, 0, -20)}
    keys = [(1, {}, (0, 0, 0)), (8, raised, (0, 0, 0))]
    for i, frame in enumerate(range(14, 38, 6)):
        side = -25 if i % 2 == 0 else 15
        keys.append((frame, merged(raised, {"LowerArm.R": (0, 0, side)}), (0, 0, 0)))
    keys += [(44, raised, (0, 0, 0)), (51, {}, (0, 0, 0))]
    cycle(rig, "Wave", 51, keys)
    # Бокс: стойка (кулаки у лица) и прямой правой из неё.
    guard_right = {"UpperArm.R": (40, 0, 25), "LowerArm.R": (115, 0, 0), "Hand.R": (-10, 0, 0)}
    guard = merged(guard_right, mirrored(guard_right), {"Spine": (-6, 0, 0)}, idle_legs_bent())
    cycle(rig, "Guard", 41, [
        (1, guard, (0, 0, -0.04)),
        (21, merged(guard, {"Chest": (2, 0, 0)}), (0, 0, -0.03)),
        (41, guard, (0, 0, -0.04)),
    ])
    jab = merged(guard, {"UpperArm.R": (48, 0, -17), "LowerArm.R": (-110, 0, 0), "Spine": (-6, 0, 0)})
    cycle(rig, "Punch", 13, [
        (1, guard, (0, 0, -0.04)),
        (5, jab, (0, 0.04, -0.04)),
        (13, guard, (0, 0, -0.04)),
    ])
    # Пропущенный удар: торс, шея и голова откидываются назад, руки
    # разлетаются, затем снова стойка.
    hit = merged(guard, {
        "Spine": (18, 0, 0), "Chest": (10, 0, 0), "Neck": (12, 0, 0), "Head": (15, 0, 0),
        "UpperArm.R": (-25, 0, -20), "UpperArm.L": (-25, 0, 20),
        "LowerArm.R": (-50, 0, 0), "LowerArm.L": (-50, 0, 0),
    })
    cycle(rig, "Hit", 13, [
        (1, guard, (0, 0, -0.04)),
        (4, hit, (0, -0.05, -0.04)),
        (13, guard, (0, 0, -0.04)),
    ])


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    output = Path(arguments[0]) if arguments else DEFAULT_OUTPUT
    clear_scene()
    bpy.context.scene.render.fps = FPS
    rig = build_armature()
    build_body(rig)
    animations(rig)
    bpy.ops.object.select_all(action="SELECT")
    output.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.export_scene.gltf(
        filepath=str(output),
        export_format="GLB",
        export_skins=True,
        export_animations=True,
        export_animation_mode="NLA_TRACKS",
        export_yup=True,
    )
    print(f"written {output}")


# Руки от первого лица (make_arms.py) берут отсюда помощники, не строя манекена.
if __name__ == "__main__":
    main()
