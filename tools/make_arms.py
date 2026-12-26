"""Руки от первого лица для боксёрского ринга витрины (examples/showcase/models/Arms.glb).

Две руки манекена (make_dummy.py) в перчатках, в пространстве камеры:
камера в начале координат смотрит на +Y Blender (после экспорта - на -Z,
вперёд движка), руки снизу у края кадра в стойке. Ключи: Guard (стойка,
повторяется), Jab (прямой левой), Cross (прямой правой с разворотом плеча).
Позы удара считаются как IK: точка кулака, локоть в сторону и вниз, кости
наводятся на суставы.

Скрипт для Blender (проверен на 5.3):

    blender -b --factory-startup --python tools/make_arms.py -- [файл.glb]
"""

import math
import sys
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_dummy  # noqa: E402

DEFAULT_OUTPUT = Path(__file__).resolve().parent.parent / "examples" / "showcase" / "models" / "Arms.glb"

GLOVE = (0.75, 0.04, 0.03, 1.0)

# Середина плеч и плечевые суставы (правая сторона, левая - зеркально по X).
CHEST = Vector((0.0, -0.08, -0.3))
SHOULDER = Vector((0.2, -0.08, -0.3))
UPPER_ARM = 0.26
FOREARM = 0.3
# Кисть в перчатке: от запястья вперёд.
GLOVE_LENGTH = 0.09
GLOVE_RADIUS = 0.055
ARM_RADIUS = 0.05

# Стойка: запястья у подбородка, у нижнего края кадра.
GUARD_WRIST = Vector((0.15, 0.4, -0.22))
# Локоть уходит вниз и чуть наружу.
ELBOW_POLE = Vector((0.4, 0.0, -1.0))


def mirrored(v):
    return Vector((-v.x, v.y, v.z))


def side_point(point, sign):
    return point if sign > 0 else mirrored(point)


def elbow_for(shoulder, wrist, pole):
    """Локоть руки shoulder - wrist с длинами UPPER_ARM и FOREARM, сгиб к pole."""
    to_wrist = wrist - shoulder
    distance = min(to_wrist.length, (UPPER_ARM + FOREARM) * 0.999)
    along = to_wrist.normalized()
    # Закон косинусов: сколько локоть от плеча вдоль линии и вбок от неё.
    a = (UPPER_ARM**2 - FOREARM**2 + distance**2) / (2.0 * distance)
    h = math.sqrt(max(UPPER_ARM**2 - a**2, 0.0))
    side = (pole - pole.dot(along) * along).normalized()
    return shoulder + along * a + side * h


def build_armature():
    data = bpy.data.armatures.new("ArmsRig")
    rig = bpy.data.objects.new("Arms", data)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    root = data.edit_bones.new("Chest")
    root.head = CHEST
    root.tail = CHEST + Vector((0, 0, 0.1))
    for side, sign in (("R", 1), ("L", -1)):
        shoulder = side_point(SHOULDER, sign)
        wrist = side_point(GUARD_WRIST, sign)
        elbow = elbow_for(shoulder, wrist, side_point(ELBOW_POLE, sign))
        knuckles = wrist + (wrist - elbow).normalized() * GLOVE_LENGTH
        chain = [
            (f"Shoulder.{side}", CHEST, shoulder, "Chest"),
            (f"UpperArm.{side}", shoulder, elbow, f"Shoulder.{side}"),
            (f"LowerArm.{side}", elbow, wrist, f"UpperArm.{side}"),
            (f"Hand.{side}", wrist, knuckles, f"LowerArm.{side}"),
        ]
        for name, head, tail, parent in chain:
            bone = data.edit_bones.new(name)
            bone.head = head
            bone.tail = tail
            bone.parent = data.edit_bones[parent]
            bone.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    return rig


def build_body(rig):
    make_dummy.material("DummyYellow", make_dummy.YELLOW)
    make_dummy.material("Glove", GLOVE)
    parts = []
    for side in ("R", "L"):
        for bone_name, radius, material_name in (
            (f"UpperArm.{side}", ARM_RADIUS, "DummyYellow"),
            (f"LowerArm.{side}", ARM_RADIUS * 0.9, "DummyYellow"),
        ):
            bone = rig.data.bones[bone_name]
            parts.append(make_dummy.capsule(f"Part.{bone_name}", bone.head_local, bone.tail_local, radius, bone_name, material_name))
        hand = rig.data.bones[f"Hand.{side}"]
        middle = (hand.head_local + hand.tail_local) / 2
        axis = (hand.tail_local - hand.head_local).normalized()
        parts.append(make_dummy.capsule(
            f"Part.Glove.{side}",
            middle - axis * GLOVE_RADIUS * 0.3,
            middle + axis * GLOVE_RADIUS * 0.3,
            GLOVE_RADIUS,
            f"Hand.{side}",
            "Glove",
        ))
    bpy.ops.object.select_all(action="DESELECT")
    for part in parts:
        part.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    body = bpy.context.view_layer.objects.active
    body.name = "ArmsBody"
    body.data.name = "ArmsBody"
    body.parent = rig
    modifier = body.modifiers.new("Armature", "ARMATURE")
    modifier.object = rig
    return body


def aim_rotations(rig, directions):
    """Повороты костей (кватернионы в их осях), при которых каждая кость из
    directions смотрит вдоль своего направления в осях рига. Родители - раньше
    детей; кость без направления остаётся в позе привязки."""
    world = {}
    rotations = {}
    for bone in rig.data.bones:
        rest = bone.matrix_local.to_3x3()
        parent = bone.parent
        # Поворот кости в осях рига при нулевом собственном повороте.
        base = world[parent.name] @ parent.matrix_local.to_3x3().inverted() @ rest if parent else rest
        rotation = Matrix.Identity(3).to_quaternion()
        if bone.name in directions:
            local = base.inverted() @ directions[bone.name].normalized()
            rotation = Vector((0, 1, 0)).rotation_difference(local)
        rotations[bone.name] = rotation
        world[bone.name] = base @ rotation.to_matrix()
    return rotations


def arm_pose(sign, wrist, shoulder_turn=0.0):
    """Направления костей руки: плечо повёрнуто вперёд на shoulder_turn
    градусов вокруг вертикали, кулак - в точке wrist."""
    side = "R" if sign > 0 else "L"
    turn = Matrix.Rotation(math.radians(shoulder_turn * sign), 3, "Z")
    shoulder = CHEST + turn @ (side_point(SHOULDER, sign) - CHEST)
    elbow = elbow_for(shoulder, wrist, side_point(ELBOW_POLE, sign))
    return {
        f"Shoulder.{side}": shoulder - CHEST,
        f"UpperArm.{side}": elbow - shoulder,
        f"LowerArm.{side}": wrist - elbow,
        f"Hand.{side}": wrist - elbow,
    }


def guard(sign, lift=0.0):
    return arm_pose(sign, side_point(GUARD_WRIST + Vector((0, 0, lift)), sign))


def key(rig, frame, directions):
    for name, rotation in aim_rotations(rig, directions).items():
        bone = rig.pose.bones[name]
        bone.rotation_mode = "QUATERNION"
        bone.rotation_quaternion = rotation
        bone.keyframe_insert("rotation_quaternion", frame=frame)


def clip(rig, name, keys):
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    rig.animation_data_create()
    rig.animation_data.action = action
    for frame, directions in keys:
        key(rig, frame, directions)
    track = rig.animation_data.nla_tracks.new()
    track.name = name
    track.strips.new(name, 1, action)
    rig.animation_data.action = None


def animations(rig):
    stance = {**guard(1), **guard(-1)}
    breathe = {**guard(1, 0.012), **guard(-1, 0.012)}
    clip(rig, "Guard", [(1, stance), (23, breathe), (45, stance)])
    # Прямой: кулак по средней линии вперёд на длину руки, плечо следом.
    jab = {**guard(1), **arm_pose(-1, Vector((-0.03, 0.5, -0.05)), 15.0)}
    clip(rig, "Jab", [(1, stance), (4, jab), (6, jab), (12, stance)])
    cross = {**guard(-1, 0.02), **arm_pose(1, Vector((0.02, 0.52, -0.05)), 30.0)}
    clip(rig, "Cross", [(1, stance), (5, cross), (7, cross), (15, stance)])


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    output = Path(arguments[0]) if arguments else DEFAULT_OUTPUT
    make_dummy.clear_scene()
    bpy.context.scene.render.fps = make_dummy.FPS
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


main()
