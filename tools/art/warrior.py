"""Build the Astonia 4 proof warrior procedurally in Blender and bake it.

Run headless (Blender 4.4 or newer, tested with 5.3):

    blender -b --factory-startup --python tools/art/warrior.py -- [options]

It builds, from nothing but Python:
  * a stylized low-poly armored warrior: one skinned body mesh, plus a sword
    and a shield as separate skinned meshes (the client can hide them),
  * a simple armature (root, hips, spine, chest, head, arms, hands, legs, feet),
  * one Blender Action per game action (idle, walk, attack1..3, use, take,
    cast, cast_self, die), keyed on every frame from the pose functions below,
  * an orthographic camera and key/fill lights matching the original sprites,
    read from tools/art/projection.json (see measure_projection.py),
and writes:
  * res/models/warrior.a4m: the baked model in our own binary format
    (documented in tools/art/README.md), loaded by the client,
  * <out>/warrior.blend: the scene, to open and tweak in Blender,
  * <out>/warrior.glb: the same rig and actions as glTF (optional, for other tools).

Conventions: Z up, one world unit = one tile edge, the rest pose faces -Y,
the character's right side is -X.
"""

import argparse
import json
import math
import os
import struct
import sys

import bmesh
import bpy
from mathutils import Matrix, Quaternion, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))

# Frames per action at FPS. The client plays an action over the server's
# duration for it, so these only set how finely the motion is sampled.
FPS = 24
ACTIONS = {
    # name: (frames, loops)
    "idle": (48, True),
    "walk": (16, True),  # one full stride cycle per tile step
    "attack1": (16, False),  # overhead chop
    "attack2": (16, False),  # horizontal slash
    "attack3": (16, False),  # thrust
    "use": (16, False),  # reach forward (use / give)
    "take": (16, False),  # bend down (take / drop)
    "cast": (16, False),  # throw a spell forward (fireball, lightning ball, bless/heal other)
    "cast_self": (16, False),  # self spell (magic shield, flash, bless, heal, warcry, ...)
    "die": (24, False),
}


def parse_args():
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    ap = argparse.ArgumentParser(prog="warrior.py")
    ap.add_argument("--out", default=os.path.join(HERE, "out"), help="folder for warrior.blend / warrior.glb (gitignored)")
    ap.add_argument("--model", default=os.path.join(REPO, "res", "models", "warrior.a4m"), help="baked model path")
    ap.add_argument("--projection", default=os.path.join(HERE, "projection.json"))
    ap.add_argument("--elevation", type=float, default=None, help="camera elevation in degrees for the .blend camera (default: measured, 30)")
    ap.add_argument("--light-azimuth", type=float, default=-60.0, help="key light in the .blend, degrees around the vertical: 0 = from the camera, -90 = from screen left")
    ap.add_argument("--light-elevation", type=float, default=50.0)
    ap.add_argument("--no-blend", action="store_true", help="skip saving warrior.blend")
    ap.add_argument("--no-glb", action="store_true", help="skip the .glb export")
    return ap.parse_args(argv)


# ---------------------------------------------------------------- materials


def srgb_to_linear(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


# name: (sRGB colour, roughness, metallic, colour key)
# Colour keys follow the player colour channels of the original art
# (src/sdl/sdl_effects.c sdl_colorize_pix): 1 = c1 (tunic, pure green in the
# sprites), 2 = c2 (trousers, blue), 3 = c3 (hair, red). The client replaces
# keyed colours with the player's chosen colours.
PALETTE = {
    "tunic": ((0.10, 0.62, 0.14), 0.8, 0.0, 1),
    "pants": ((0.12, 0.18, 0.60), 0.8, 0.0, 2),
    "hair": ((0.66, 0.14, 0.08), 0.7, 0.0, 3),
    "skin": ((0.86, 0.64, 0.50), 0.6, 0.0, 0),
    "steel": ((0.66, 0.68, 0.71), 0.35, 1.0, 0),
    "dark_steel": ((0.38, 0.39, 0.42), 0.4, 1.0, 0),
    "leather": ((0.42, 0.28, 0.17), 0.75, 0.0, 0),
    "wood": ((0.48, 0.34, 0.21), 0.8, 0.0, 0),
    "gold": ((0.82, 0.66, 0.28), 0.35, 1.0, 0),
    "blade": ((0.86, 0.88, 0.91), 0.25, 1.0, 0),
}


def make_materials():
    mats = {}
    for name, (rgb, rough, metal, key) in PALETTE.items():
        m = bpy.data.materials.new("A4_" + name)
        m.use_nodes = True
        bsdf = m.node_tree.nodes.get("Principled BSDF")
        lin = tuple(srgb_to_linear(c) for c in rgb)
        bsdf.inputs["Base Color"].default_value = (*lin, 1.0)
        bsdf.inputs["Roughness"].default_value = rough
        bsdf.inputs["Metallic"].default_value = metal
        m.diffuse_color = (*lin, 1.0)
        m["a4_srgb"] = rgb
        m["a4_key"] = key
        mats[name] = m
    return mats


# ---------------------------------------------------------------- armature

# name: (head, tail, parent)
BONES = {
    "root": ((0, 0, 0), (0, 0, 0.25), None),
    "hips": ((0, 0, 0.95), (0, 0, 1.06), "root"),
    "spine": ((0, 0, 1.06), (0, 0, 1.33), "hips"),
    "chest": ((0, 0, 1.33), (0, 0, 1.56), "spine"),
    "head": ((0, 0, 1.56), (0, 0, 1.86), "chest"),
}
for _side, _sx in (("R", -1), ("L", 1)):
    BONES.update(
        {
            "upper_arm." + _side: ((0.21 * _sx, 0, 1.50), (0.25 * _sx, 0, 1.24), "chest"),
            "forearm." + _side: ((0.25 * _sx, 0, 1.24), (0.27 * _sx, -0.02, 0.99), "upper_arm." + _side),
            "hand." + _side: ((0.27 * _sx, -0.02, 0.99), (0.27 * _sx, -0.04, 0.89), "forearm." + _side),
            "thigh." + _side: ((0.10 * _sx, 0, 0.95), (0.11 * _sx, 0, 0.52), "hips"),
            "shin." + _side: ((0.11 * _sx, 0, 0.52), (0.11 * _sx, 0.01, 0.10), "thigh." + _side),
            "foot." + _side: ((0.11 * _sx, 0.01, 0.10), (0.11 * _sx, -0.14, 0.03), "shin." + _side),
        }
    )
BONE_NAMES = list(BONES)


def make_armature():
    data = bpy.data.armatures.new("WarriorRig")
    arm = bpy.data.objects.new("WarriorRig", data)
    bpy.context.scene.collection.objects.link(arm)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    for name, (head, tail, parent) in BONES.items():
        eb = data.edit_bones.new(name)
        eb.head = head
        eb.tail = tail
        eb.roll = 0.0
        if parent:
            eb.parent = data.edit_bones[parent]
            eb.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
    return arm


# ---------------------------------------------------------------- mesh parts


def seg_matrix(a, b, radius_x, radius_y=None):
    """Matrix mapping a unit cylinder (z from -1 to 1, radius 1) onto segment a-b."""
    a, b = Vector(a), Vector(b)
    radius_y = radius_x if radius_y is None else radius_y
    d = b - a
    q = Vector((0, 0, 1)).rotation_difference(d.normalized())
    return Matrix.Translation((a + b) / 2) @ q.to_matrix().to_4x4() @ Matrix.Diagonal((radius_x, radius_y, d.length / 2, 1))


def box_matrix(center, size, rot=None):
    m = Matrix.Translation(center)
    if rot is not None:
        m = m @ rot.to_4x4()
    return m @ Matrix.Diagonal((size[0] / 2, size[1] / 2, size[2] / 2, 1))


class MeshBuilder:
    """Builds one skinned mesh from primitives, each fully weighted to one bone."""

    def __init__(self, mats):
        self.bm = bmesh.new()
        self.deform = self.bm.verts.layers.deform.verify()
        self.mats = mats
        self.mat_index = {}
        self.groups = {}

    def _finish(self, verts, mat, bone, matrix):
        bmesh.ops.transform(self.bm, matrix=matrix, verts=verts)
        gi = self.groups.setdefault(bone, len(self.groups))
        mi = self.mat_index.setdefault(mat, len(self.mat_index))
        vset = set(verts)
        for v in verts:
            v[self.deform][gi] = 1.0
        for f in self.bm.faces:
            if f.verts[0] in vset:
                f.material_index = mi
                f.smooth = False

    def cube(self, matrix, mat, bone):
        self._finish(bmesh.ops.create_cube(self.bm, size=2.0)["verts"], mat, bone, matrix)

    def cyl(self, matrix, mat, bone, segs=8, r1=1.0, r2=1.0):
        r = bmesh.ops.create_cone(self.bm, cap_ends=True, cap_tris=False, segments=segs, radius1=r1, radius2=r2, depth=2.0)
        self._finish(r["verts"], mat, bone, matrix)

    def sphere(self, matrix, mat, bone, u=8, v=6):
        self._finish(bmesh.ops.create_uvsphere(self.bm, u_segments=u, v_segments=v, radius=1.0)["verts"], mat, bone, matrix)

    def to_object(self, name, arm):
        me = bpy.data.meshes.new(name)
        bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces)
        self.bm.to_mesh(me)
        self.bm.free()
        for mat in sorted(self.mat_index, key=self.mat_index.get):
            me.materials.append(self.mats[mat])
        obj = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(obj)
        for bone in sorted(self.groups, key=self.groups.get):
            obj.vertex_groups.new(name=bone)
        obj.parent = arm
        mod = obj.modifiers.new("Armature", "ARMATURE")
        mod.object = arm
        return obj


def build_body(mats, arm):
    mb = MeshBuilder(mats)
    # head, hair, neck
    mb.sphere(Matrix.Translation((0, 0, 1.69)) @ Matrix.Diagonal((0.098, 0.105, 0.118, 1)), "skin", "head")
    mb.sphere(Matrix.Translation((0, 0.028, 1.735)) @ Matrix.Diagonal((0.108, 0.108, 0.098, 1)), "hair", "head")
    mb.cube(box_matrix((0, -0.093, 1.70), (0.05, 0.03, 0.035)), "skin", "head")  # nose
    mb.cyl(seg_matrix((0, 0, 1.53), (0, 0, 1.62), 0.045), "skin", "chest", segs=6)
    # torso
    mb.cyl(seg_matrix((0, 0, 1.30), (0, 0, 1.56), 0.19, 0.12), "tunic", "chest", segs=8, r1=0.88, r2=1.0)
    mb.cyl(seg_matrix((0, -0.005, 1.33), (0, -0.005, 1.55), 0.205, 0.135), "steel", "chest", segs=8, r1=0.85, r2=1.0)  # breastplate and back plate
    mb.cube(box_matrix((0, -0.137, 1.44), (0.05, 0.01, 0.18)), "gold", "chest")  # ridge
    mb.cyl(seg_matrix((0, 0, 1.06), (0, 0, 1.32), 0.155, 0.105), "tunic", "spine")
    mb.cyl(seg_matrix((0, 0, 1.01), (0, 0, 1.08), 0.168, 0.115), "leather", "hips")  # belt
    mb.cube(box_matrix((0, -0.118, 1.045), (0.06, 0.02, 0.05)), "gold", "hips")  # buckle
    mb.cyl(seg_matrix((0, 0, 0.90), (0, 0, 1.02), 0.16, 0.11), "pants", "hips")
    for sx in (-1, 1):  # tassets (armour skirt plates)
        mb.cube(box_matrix((0.08 * sx, -0.10, 0.94), (0.12, 0.03, 0.14)), "dark_steel", "hips")
    for side, sx in (("R", -1), ("L", 1)):
        sh, el, wr = (Vector(BONES[b + side][0]) for b in ("upper_arm.", "forearm.", "hand."))
        mb.sphere(Matrix.Translation(sh + Vector((0.02 * sx, 0, 0.02))) @ Matrix.Diagonal((0.095, 0.09, 0.07, 1)), "steel", "upper_arm." + side)
        mb.cyl(seg_matrix(sh, el, 0.048), "tunic", "upper_arm." + side, segs=6)
        mb.cyl(seg_matrix(el, wr, 0.047), "steel", "forearm." + side, segs=6, r1=0.85, r2=1.0)
        mb.cube(box_matrix(wr + Vector((0, -0.01, -0.045)), (0.055, 0.075, 0.09)), "skin", "hand." + side)
        hp, kn, an = (Vector(BONES[b + side][0]) for b in ("thigh.", "shin.", "foot."))
        mb.cyl(seg_matrix(hp, kn, 0.085), "pants", "thigh." + side, segs=7, r1=0.8, r2=1.0)
        mb.sphere(Matrix.Translation(kn + Vector((0, -0.04, 0))) @ Matrix.Diagonal((0.055, 0.04, 0.055, 1)), "steel", "shin." + side, u=6, v=4)
        mb.cyl(seg_matrix(kn, an, 0.062), "leather", "shin." + side, segs=7, r1=0.85, r2=1.0)
        mb.cube(box_matrix(kn.lerp(an, 0.45) + Vector((0, -0.05, 0)), (0.09, 0.03, 0.26)), "steel", "shin." + side)  # greave
        mb.cube(box_matrix((an.x, -0.045, 0.045), (0.10, 0.22, 0.09)), "leather", "foot." + side)
    return mb.to_object("WarriorBody", arm)


def build_sword(mats, arm):
    mb = MeshBuilder(mats)
    grip = Vector((-0.27, -0.045, 0.935))
    d = Vector((0, -0.42, -0.91)).normalized()  # rest pose: blade down and a little forward
    mb.cyl(seg_matrix(grip - d * 0.07, grip + d * 0.06, 0.017), "leather", "hand.R", segs=6)
    mb.sphere(Matrix.Translation(grip - d * 0.085) @ Matrix.Diagonal((0.024, 0.024, 0.024, 1)), "gold", "hand.R", u=6, v=4)
    rot = Vector((0, 0, 1)).rotation_difference(d).to_matrix()
    mb.cube(box_matrix(grip + d * 0.07, (0.17, 0.03, 0.025), rot), "dark_steel", "hand.R")  # cross guard
    mb.cube(box_matrix(grip + d * 0.40, (0.075, 0.03, 0.62), rot), "blade", "hand.R")
    return mb.to_object("WarriorSword", arm)


def build_shield(mats, arm):
    mb = MeshBuilder(mats)
    c = Vector((0.335, -0.06, 1.10))
    n = Vector((0.75, -0.66, 0)).normalized()  # faces out and forward
    base = Matrix.Translation(c) @ Vector((0, 0, 1)).rotation_difference(n).to_matrix().to_4x4()
    mb.cyl(base @ Matrix.Diagonal((0.21, 0.21, 0.018, 1)), "wood", "forearm.L", segs=10)
    mb.cyl(base @ Matrix.Translation((0, 0, -0.006)) @ Matrix.Diagonal((0.225, 0.225, 0.012, 1)), "dark_steel", "forearm.L", segs=10)
    mb.sphere(base @ Matrix.Translation((0, 0, 0.02)) @ Matrix.Diagonal((0.06, 0.06, 0.035, 1)), "steel", "forearm.L", u=8, v=4)
    return mb.to_object("WarriorShield", arm)


# ---------------------------------------------------------------- poses

X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
# Readable rotation axes in rest (armature) space, positive angle:
FWD = -X  # hanging limb swings forward (hand/foot toward -Y)
BEND = X  # upright bone bends forward (top toward -Y); also knee bend (foot back)
TURN_L = Z  # turn toward the character's left (+X)


def out(side):
    return Y if side == "R" else -Y  # arm raised sideways, away from the body


def ease(t):
    return 0.5 - 0.5 * math.cos(math.pi * max(0.0, min(1.0, t)))


def keys(t, pts):
    """Piecewise eased interpolation through [(time, value), ...]."""
    if t <= pts[0][0]:
        return pts[0][1]
    for (t0, v0), (t1, v1) in zip(pts, pts[1:]):
        if t <= t1:
            return v0 + (v1 - v0) * ease((t - t0) / (t1 - t0))
    return pts[-1][1]


def base_pose():
    """Guard stance shared by most actions: arms a little forward and out."""
    return {
        "upper_arm.R": [(FWD, 12), (out("R"), 8)],
        "forearm.R": [(FWD, 25)],
        "upper_arm.L": [(FWD, 18), (out("L"), 12)],
        "forearm.L": [(FWD, 45)],
    }


def pose_idle(t):
    b = math.sin(2 * math.pi * t)
    p = base_pose()
    p["chest"] = [(BEND, 1.5 * b)]
    p["head"] = [(TURN_L, 4 * math.sin(2 * math.pi * t + 1.0))]
    p["upper_arm.R"].append((FWD, 2 * b))
    p["upper_arm.L"].append((FWD, -2 * b))
    return p, (0, 0, -0.004 * (1 + b))


def pose_walk(t):
    s = math.sin(2 * math.pi * t)
    c = math.cos(2 * math.pi * t)
    p = {
        "thigh.R": [(FWD, 28 * s)],
        "thigh.L": [(FWD, -28 * s)],
        "shin.R": [(BEND, 6 + 35 * max(0.0, -c) * (1.0 if s < 0.3 else 0.4))],
        "shin.L": [(BEND, 6 + 35 * max(0.0, c) * (1.0 if s > -0.3 else 0.4))],
        "foot.R": [(BEND, -8 * s)],
        "foot.L": [(BEND, 8 * s)],
        "upper_arm.R": [(FWD, 10 - 22 * s), (out("R"), 8)],
        "forearm.R": [(FWD, 25 + 8 * max(0.0, -s))],
        "upper_arm.L": [(FWD, 18 + 10 * s), (out("L"), 12)],
        "forearm.L": [(FWD, 45)],
        "spine": [(BEND, 4), (TURN_L, 6 * s)],
        "chest": [(TURN_L, -9 * s)],
        "hips": [(TURN_L, -5 * s)],
    }
    return p, (0, 0, 0.035 * abs(c) - 0.035)


def pose_attack1(t):  # overhead chop
    p = base_pose()
    p["upper_arm.R"] = [(FWD, keys(t, [(0, 12), (0.35, 165), (0.5, 170), (0.7, 40), (1, 12)])), (out("R"), keys(t, [(0, 8), (0.4, 20), (0.7, 5), (1, 8)]))]
    p["forearm.R"] = [(FWD, keys(t, [(0, 25), (0.4, 60), (0.65, 10), (1, 25)]))]
    p["hand.R"] = [(BEND, keys(t, [(0, 0), (0.4, 30), (0.7, -10), (1, 0)]))]
    p["spine"] = [(BEND, keys(t, [(0, 0), (0.4, -10), (0.7, 18), (1, 0)]))]
    p["chest"] = [(TURN_L, keys(t, [(0, 0), (0.4, 15), (0.7, -10), (1, 0)]))]
    p["thigh.R"] = [(FWD, keys(t, [(0, 0), (0.5, 22), (1, 0)]))]
    p["shin.R"] = [(BEND, keys(t, [(0, 0), (0.6, 18), (1, 0)]))]
    p["thigh.L"] = [(FWD, keys(t, [(0, 0), (0.6, -12), (1, 0)]))]
    return p, (0, 0, keys(t, [(0, 0), (0.7, -0.05), (1, 0)]))


def pose_attack2(t):  # horizontal slash, right to left
    p = base_pose()
    p["upper_arm.R"] = [(out("R"), keys(t, [(0, 8), (0.3, 75), (0.75, 70), (1, 8)])), (FWD, keys(t, [(0, 12), (0.3, -40), (0.7, 95), (1, 12)]))]
    p["forearm.R"] = [(FWD, keys(t, [(0, 25), (0.3, 50), (0.65, 5), (1, 25)]))]
    p["spine"] = [(TURN_L, keys(t, [(0, 0), (0.3, -35), (0.75, 40), (1, 0)])), (BEND, 6)]
    p["chest"] = [(TURN_L, keys(t, [(0, 0), (0.3, -15), (0.75, 20), (1, 0)]))]
    p["thigh.R"] = [(FWD, keys(t, [(0, 0), (0.4, 15), (1, 0)]))]
    p["shin.R"] = [(BEND, keys(t, [(0, 0), (0.5, 15), (1, 0)]))]
    return p, (0, 0, keys(t, [(0, 0), (0.6, -0.03), (1, 0)]))


def pose_attack3(t):  # thrust with a lunge
    p = base_pose()
    p["upper_arm.R"] = [(FWD, keys(t, [(0, 12), (0.35, 30), (0.6, 85), (1, 12)])), (out("R"), keys(t, [(0, 8), (0.35, 25), (0.6, 2), (1, 8)]))]
    p["forearm.R"] = [(FWD, keys(t, [(0, 25), (0.35, 100), (0.6, 0), (1, 25)]))]
    p["hand.R"] = [(BEND, keys(t, [(0, 0), (0.35, -30), (0.6, -45), (1, 0)]))]
    p["spine"] = [(BEND, keys(t, [(0, 0), (0.35, -5), (0.6, 15), (1, 0)])), (TURN_L, keys(t, [(0, 0), (0.35, 25), (0.6, -15), (1, 0)]))]
    p["thigh.R"] = [(FWD, keys(t, [(0, 0), (0.6, 35), (1, 0)]))]
    p["shin.R"] = [(BEND, keys(t, [(0, 0), (0.6, 30), (1, 0)]))]
    p["thigh.L"] = [(FWD, keys(t, [(0, 0), (0.6, -20), (1, 0)]))]
    p["shin.L"] = [(BEND, keys(t, [(0, 0), (0.6, 15), (1, 0)]))]
    return p, (0, keys(t, [(0, 0), (0.6, -0.12), (1, 0)]), keys(t, [(0, 0), (0.6, -0.07), (1, 0)]))


def pose_use(t):  # reach forward
    r = keys(t, [(0, 0), (0.45, 1), (0.6, 1), (1, 0)])
    p = base_pose()
    p["upper_arm.L"] = [(FWD, 18 + 55 * r), (out("L"), 12 - 6 * r)]
    p["forearm.L"] = [(FWD, 45 - 30 * r)]
    p["spine"] = [(BEND, 14 * r)]
    p["head"] = [(BEND, 10 * r)]
    return p, (0, 0, 0)


def pose_take(t):  # bend down to the ground
    r = keys(t, [(0, 0), (0.45, 1), (0.6, 1), (1, 0)])
    p = base_pose()
    p["spine"] = [(BEND, 35 * r)]
    p["chest"] = [(BEND, 15 * r)]
    p["head"] = [(BEND, -10 * r)]
    p["upper_arm.L"] = [(FWD, 18 + 50 * r), (out("L"), 12)]
    p["forearm.L"] = [(FWD, 45 - 35 * r)]
    for side in "RL":
        p["thigh." + side] = [(FWD, 45 * r)]
        p["shin." + side] = [(BEND, 80 * r)]
        p["foot." + side] = [(BEND, -35 * r)]
    return p, (0, 0.06 * r, -0.2 * r)


def pose_cast(t):  # wind up, throw forward
    p = base_pose()
    p["upper_arm.L"] = [(FWD, keys(t, [(0, 18), (0.35, 140), (0.6, 80), (1, 18)])), (out("L"), keys(t, [(0, 12), (0.35, 25), (1, 12)]))]
    p["forearm.L"] = [(FWD, keys(t, [(0, 45), (0.35, 70), (0.6, 0), (1, 45)]))]
    p["spine"] = [(BEND, keys(t, [(0, 0), (0.35, -8), (0.6, 12), (1, 0)])), (TURN_L, keys(t, [(0, 0), (0.35, 20), (0.6, -10), (1, 0)]))]
    p["thigh.L"] = [(FWD, keys(t, [(0, 0), (0.6, 18), (1, 0)]))]
    return p, (0, 0, 0)


def pose_cast_self(t):  # arms up and out
    r = keys(t, [(0, 0), (0.4, 1), (0.7, 1), (1, 0)])
    p = base_pose()
    for side in "RL":
        p["upper_arm." + side] = [(out(side), 10 + 70 * r), (FWD, 15 + 40 * r)]
        p["forearm." + side] = [(FWD, 30 - 20 * r)]
    p["head"] = [(BEND, -15 * r)]
    p["chest"] = [(BEND, -8 * r)]
    return p, (0, 0, 0.02 * r)


def pose_die(t):  # stagger, fall on the back
    f = keys(t, [(0, 0), (0.25, 0.08), (0.8, 1), (1, 1)])
    p = base_pose()
    p["root"] = [(BEND, -88 * f)]
    p["spine"] = [(BEND, keys(t, [(0, 0), (0.25, 25), (0.8, -5), (1, 0)]))]
    p["head"] = [(BEND, keys(t, [(0, 0), (0.3, 20), (0.85, -15), (1, -10)]))]
    p["upper_arm.R"] = [(out("R"), keys(t, [(0, 8), (0.8, 55), (1, 50)])), (FWD, keys(t, [(0, 12), (0.5, 60), (1, 20)]))]
    p["upper_arm.L"] = [(out("L"), keys(t, [(0, 12), (0.8, 50), (1, 45)])), (FWD, keys(t, [(0, 18), (0.5, 50), (1, 10)]))]
    for side, k in (("R", 1.0), ("L", 0.6)):
        p["thigh." + side] = [(FWD, keys(t, [(0, 0), (0.3, 30 * k), (0.8, 25 * k), (1, 15 * k)]))]
        p["shin." + side] = [(BEND, keys(t, [(0, 0), (0.3, 50 * k), (0.8, 30 * k), (1, 20 * k)]))]
    # lift the pivot so the lying body rests on the ground instead of sinking in
    return p, (0, 0, keys(t, [(0, 0), (0.25, -0.03), (0.8, 0.13), (1, 0.13)]))


POSES = {
    "idle": pose_idle,
    "walk": pose_walk,
    "attack1": pose_attack1,
    "attack2": pose_attack2,
    "attack3": pose_attack3,
    "use": pose_use,
    "take": pose_take,
    "cast": pose_cast,
    "cast_self": pose_cast_self,
    "die": pose_die,
}


def apply_pose(arm, pose, root_offset):
    """Set pose bones from (axis in rest armature space, degrees) lists."""
    for pb in arm.pose.bones:
        inv = pb.bone.matrix_local.to_3x3().inverted()
        q = Quaternion()
        for axis, deg in pose.get(pb.name, []):
            q = Quaternion(inv @ axis, math.radians(deg)) @ q
        pb.rotation_quaternion = q
        pb.location = (0, 0, 0)
    root = arm.pose.bones["root"]
    root.location = root.bone.matrix_local.to_3x3().inverted() @ Vector(root_offset)


def make_actions(arm):
    """One Action per game action, keyed on every frame, stacked on muted NLA tracks.

    Returns {action: [per-sample list of per-bone 3x4 pose matrices]} for the bake.
    """
    arm.animation_data_create()
    ad = arm.animation_data
    samples = {}
    for name, (frames, loops) in ACTIONS.items():
        act = bpy.data.actions.new(name)
        act.use_fake_user = True
        ad.action = act
        # loops get frames+1 keys (last = first) so Blender plays a clean cycle;
        # the bake stores only the first `frames` samples and a loop flag.
        n_keys = frames + 1 if loops else frames
        samples[name] = []
        for i in range(n_keys):
            t = i / frames if loops else i / max(1, frames - 1)
            pose, root_offset = POSES[name](t)
            apply_pose(arm, pose, root_offset)
            bpy.context.view_layer.update()
            for pb in arm.pose.bones:
                pb.keyframe_insert("rotation_quaternion", frame=1 + i, group=pb.name)
                if pb.name == "root":
                    pb.keyframe_insert("location", frame=1 + i, group=pb.name)
            if i < frames:
                samples[name].append([arm.pose.bones[b].matrix.copy() for b in BONE_NAMES])
        act.use_frame_range = True
        act.frame_range = (1, n_keys)
        ad.action = None
        track = ad.nla_tracks.new()
        track.name = name
        track.strips.new(name, 1, act)
        track.mute = True
    apply_pose(arm, {}, (0, 0, 0))
    return samples


# ---------------------------------------------------------------- bake (.a4m)

A4M_MAGIC = b"A4M\0"
A4M_VERSION = 1
PART_IDS = {"WarriorBody": 0, "WarriorSword": 1, "WarriorShield": 2}


def mat34(m):
    return [m[r][c] for r in range(3) for c in range(4)]


def bake(path, objects, arm, samples):
    """Write the .a4m file. Layout documented in tools/art/README.md."""
    verts = bytearray()
    indices = []
    nverts = 0
    bone_index = {b: i for i, b in enumerate(BONE_NAMES)}
    for obj in objects:
        me = obj.data
        group_bone = {g.index: bone_index[g.name] for g in obj.vertex_groups}
        part = PART_IDS[obj.name]
        for poly in me.polygons:
            mat = me.materials[poly.material_index]
            rgb = mat["a4_srgb"]
            key = int(mat["a4_key"])
            n = poly.normal
            corner = []
            for vi in poly.vertices:
                v = me.vertices[vi]
                bones = sorted(((g.weight, group_bone[g.group]) for g in v.groups if g.weight > 0), reverse=True)[:4]
                total = sum(w for w, _ in bones) or 1.0
                bi = [b for _, b in bones] + [0] * (4 - len(bones))
                bw = [int(round(255 * w / total)) for w, _ in bones] + [0] * (4 - len(bones))
                bw[0] += 255 - sum(bw)  # weights sum to exactly 255
                verts += struct.pack("<3f3f4B4B4BBB2x", *v.co, *n, *(int(round(c * 255)) for c in rgb), 255, *bi, *bw, key, part)
                corner.append(nverts)
                nverts += 1
            for k in range(1, len(corner) - 1):  # convex faces: fan
                indices += [corner[0], corner[k], corner[k + 1]]
    if nverts > 65535:
        raise RuntimeError("too many vertices for 16-bit indices: %d" % nverts)

    out = bytearray()
    out += struct.pack("<4sHHIIHHf8x", A4M_MAGIC, A4M_VERSION, 32, nverts, len(indices), len(BONE_NAMES), len(ACTIONS), float(FPS))
    out += verts
    out += struct.pack("<%dH" % len(indices), *indices)
    if len(indices) % 2:
        out += b"\0\0"  # keep 4-byte alignment
    for name in BONE_NAMES:
        parent = BONES[name][2]
        out += struct.pack("<32shH12f", name.encode(), BONE_NAMES.index(parent) if parent else -1, 0, *mat34(arm.data.bones[name].matrix_local))
    for name, (frames, loops) in ACTIONS.items():
        out += struct.pack("<32sHH", name.encode(), frames, 1 if loops else 0)
        for sample in samples[name]:
            for m in sample:
                out += struct.pack("<12f", *mat34(m))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(out)
    print("A4: baked %s (%d bytes, %d verts, %d triangles, %d bones, %d actions)" % (path, len(out), nverts, len(indices) // 3, len(BONE_NAMES), len(ACTIONS)))


# ---------------------------------------------------------------- camera, lights (for the .blend)


def setup_camera_and_lights(args, proj):
    scene = bpy.context.scene
    elev = args.elevation if args.elevation is not None else proj["camera"]["elevation_deg"]
    ppu = proj["camera"]["px_per_unit_1x"]
    w, h = proj["sprite"]["canvas_px_1x"]
    cam_data = bpy.data.cameras.new("SpriteCamera")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = max(w, h) / ppu
    cam = bpy.data.objects.new("SpriteCamera", cam_data)
    scene.collection.objects.link(cam)
    e = math.radians(elev)
    pos = Vector((0, -math.cos(e), math.sin(e))) * 20.0  # camera on the -Y side
    cam.matrix_world = Matrix.Translation(pos) @ (-pos).to_track_quat("-Z", "Y").to_matrix().to_4x4()
    scene.camera = cam
    key = bpy.data.lights.new("KeyLight", "SUN")
    key.energy = 3.0
    key_obj = bpy.data.objects.new("KeyLight", key)
    scene.collection.objects.link(key_obj)
    az = math.radians(-90.0 - args.light_azimuth)
    el = math.radians(args.light_elevation)
    to_light = Vector((math.cos(az) * math.cos(el), math.sin(az) * math.cos(el), math.sin(el)))
    key_obj.rotation_euler = (-to_light).to_track_quat("-Z", "Y").to_euler()
    scene.render.resolution_x = w * 4
    scene.render.resolution_y = h * 4
    scene.render.film_transparent = True
    scene.render.fps = FPS


def main():
    args = parse_args()
    with open(args.projection) as f:
        proj = json.load(f)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    mats = make_materials()
    arm = make_armature()
    objects = [build_body(mats, arm), build_sword(mats, arm), build_shield(mats, arm)]
    samples = make_actions(arm)
    bake(args.model, objects, arm, samples)
    setup_camera_and_lights(args, proj)
    bpy.context.scene.frame_start = 1
    bpy.context.scene.frame_end = max(f + 1 for f, _ in ACTIONS.values())
    if not args.no_blend or not args.no_glb:
        os.makedirs(args.out, exist_ok=True)
    if not args.no_blend:
        path = os.path.join(args.out, "warrior.blend")
        bpy.ops.wm.save_as_mainfile(filepath=path, compress=True)
        print("A4: saved " + path)
    if not args.no_glb:
        path = os.path.join(args.out, "warrior.glb")
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_cameras=False, export_lights=False, export_animations=True, export_animation_mode="ACTIONS", export_skins=True)
        print("A4: exported " + path)


if __name__ == "__main__":
    main()
