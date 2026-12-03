"""Convert the CMU BVH clips used by the game into FBX files for Unreal Engine.

Run with Blender's Python (pip install bpy, or blender --background --python):
    python bvh_to_fbx.py <cmu-data-dir> <out-dir>

Writes:
  CMU_Skeleton.fbx   reference armature + a simple skinned proxy mesh, so Unreal
                     creates a Skeleton and Skeletal Mesh to retarget from
  A_<clip>.fbx       one animation per clip, trimmed to the useful window, 30 fps
"""
import math, os, sys
import bpy

DATA, OUT = sys.argv[-2], sys.argv[-1]
FPS = 30
HIP_H = 0.97  # standing hip height (m), same as the web game's converter

# (output name, bvh id, first frame, last frame) at 30 fps, 0-based (from tools/bvh2anim.mjs)
CLIPS = [
    ("Idle", "40_10", 30, 126), ("Walk", "16_15", 16, 50), ("Jog", "16_35", 8, 32),
    ("Run", "35_17", 10, 32), ("Sprint", "09_01", 13, 36),
    ("Kick_Pass", "10_02", 63, 110), ("Kick_Cross", "10_03", 10, 57), ("Kick_Through", "10_05", 50, 97),
    ("Kick_Shot", "10_06", 78, 125), ("Kick_Power", "11_01", 77, 124), ("Kick_Clear", "10_01", 125, 172),
    ("Jump_Header", "13_11", 12, 78),
]

def bvh_path(cid):
    subj = cid.split("_")[0]
    return os.path.join(DATA, subj.zfill(3), cid + ".bvh")

def rest_hip_height(path):
    """sum of the left-leg offsets' Y (source units) + ankle height, as in the web converter"""
    want, h, cur = ("LeftUpLeg", "LeftLeg", "LeftFoot"), 0.0, None
    for line in open(path):
        t = line.split()
        if not t: continue
        if t[0] in ("JOINT", "ROOT"): cur = t[1]
        elif t[0] == "OFFSET" and cur in want: h += -float(t[2])
        elif t[0] == "MOTION": break
    return h + 0.9

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.fps = FPS; s.render.fps_base = 1
    s.unit_settings.system = "METRIC"; s.unit_settings.scale_length = 1.0

def import_bvh(cid):
    p = bvh_path(cid)
    scale = HIP_H / rest_hip_height(p)
    bpy.ops.import_anim.bvh(filepath=p, global_scale=scale, frame_start=1, use_fps_scale=True,
                            update_scene_fps=False, update_scene_duration=True, rotate_mode="NATIVE",
                            axis_forward="-Z", axis_up="Y")
    arm = bpy.context.selected_objects[0]
    arm.name = "root"; arm.data.name = "CMU_Skeleton"
    # drop the finger joints the game doesn't use
    return arm

def proxy_mesh(arm):
    """a small box per bone, rigidly weighted to that bone, so Unreal builds a Skeletal Mesh"""
    import bmesh
    me = bpy.data.meshes.new("CMU_Proxy"); ob = bpy.data.objects.new("CMU_Proxy", me)
    bpy.context.collection.objects.link(ob)
    bm = bmesh.new(); groups = []
    for b in arm.data.bones:
        h, t = arm.matrix_world @ b.head_local, arm.matrix_world @ b.tail_local
        L = max((t - h).length, 0.02); r = 0.035
        c = (h + t) / 2
        verts = [bm.verts.new((c.x + sx * r, c.y + sy * r, c.z + sz * L / 2)) for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
        # orient roughly along the bone by placing the box between head and tail
        d = (t - h).normalized() if (t - h).length > 1e-4 else None
        if d is not None:
            for v, (sx, sy, sz) in zip(verts, [(a, b2, c2) for a in (-1, 1) for b2 in (-1, 1) for c2 in (-1, 1)]):
                base = h if sz < 0 else t
                v.co = (base.x + sx * r, base.y + sy * r, base.z)
        for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)):
            bm.faces.new([verts[i] for i in f])
        groups.append((b.name, verts))
    bm.verts.index_update(); bm.to_mesh(me)
    idx = 0
    for name, vs in groups:
        vg = ob.vertex_groups.new(name=name); vg.add(list(range(idx, idx + len(vs))), 1.0, "REPLACE"); idx += len(vs)
    mod = ob.modifiers.new("Armature", "ARMATURE"); mod.object = arm
    ob.parent = arm
    return ob

def export(path, objs, anim):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"ARMATURE", "MESH"},
                             add_leaf_bones=False, bake_anim=anim, bake_anim_use_all_actions=False,
                             bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True,
                             bake_anim_simplify_factor=0.0, apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL",
                             axis_forward="-Z", axis_up="Y", primary_bone_axis="Y", secondary_bone_axis="X",
                             armature_nodetype="NULL", mesh_smooth_type="FACE")

os.makedirs(OUT, exist_ok=True)
# reference skeleton (rest pose) + proxy mesh
reset(); arm = import_bvh("16_35")
arm.animation_data_clear()
mesh = proxy_mesh(arm)
export(os.path.join(OUT, "CMU_Skeleton.fbx"), [arm, mesh], anim=False)
print("wrote CMU_Skeleton.fbx with", len(arm.data.bones), "bones")

for name, cid, a, b in CLIPS:
    reset(); arm = import_bvh(cid)
    s = bpy.context.scene; s.frame_start, s.frame_end = a + 1, b + 1
    act = arm.animation_data.action; act.name = "A_" + name
    mesh = proxy_mesh(arm)
    export(os.path.join(OUT, f"A_{name}.fbx"), [arm, mesh], anim=True)
    print(f"wrote A_{name}.fbx ({b - a + 1} frames from {cid})")
