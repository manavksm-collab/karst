"""Editor Python: the animated crowd (needs the AnimToTexture plugin).
1. Authors the fan clips on the UE5 mannequin, keyed per frame on top of the Third Person idle:
   clap, cheer (arms up and jumping), despair (hands on head), chant (both arms pumping in time) and boo (fist shaking).
   Each arm is posed by aiming the upper arm at an elbow target and the forearm at a hand target, which works
   whatever the bones' own axes are.
2. Bakes idle, idle 2 and those five clips (in that order: the game's EFanAct) into bone textures with AnimToTexture,
   on a static copy of SKM_Manny_Simple: /Game/Footie/Crowd/SM_FanAnim, DA_FanAnim, TX_Fan*.
3. M_FanAnim / MI_FanAnim: MF_BoneAnimation plays each instance's clip from its custom data (0 time offset, 1 rate,
   2 start frame, 3 end frame); 4-6 shirt, 7-9 trousers and 10 skin tone colour the body by height.
Log: make_crowd_anims.log next to this script."""
import math
import os
import traceback

import unreal

D = os.path.dirname(os.path.abspath(__file__))
OUT = "/Game/Footie/Crowd"
SKM = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
BASE = "/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"
IDLE2 = "/Game/Mocap/Mannequin/A_Idle"
PLUGIN_TX = "/AnimToTexture/Characters/Mannequin/Textures/BoneAnimation/"
MF = "/AnimToTexture/Materials/MaterialFunctions/MF_BoneAnimation"
FPS = 30
FAN_TRIS = 1400
APE = unreal.AnimPoseExtensions
ABL = unreal.AnimationLibrary
MEL = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
log = []


# ---------------------------------------------------------------- small vector / quaternion helpers (x, y, z[, w])
def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, k): return (a[0] * k, a[1] * k, a[2] * k)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def norm(a):
    n = math.sqrt(dot(a, a)) or 1.0
    return (a[0] / n, a[1] / n, a[2] / n)


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def qinv(q): return (-q[0], -q[1], -q[2], q[3])
def qrot(q, v):
    r = qmul(qmul(q, (v[0], v[1], v[2], 0.0)), qinv(q))
    return (r[0], r[1], r[2])


def qn(q):
    n = math.sqrt(sum(c * c for c in q)) or 1.0
    return tuple(c / n for c in q)


def from_to(u, v):
    u, v = norm(u), norm(v)
    d = dot(u, v)
    if d < -0.9999:
        ax = norm(cross(u, (0, 0, 1))) if abs(u[2]) < 0.9 else norm(cross(u, (1, 0, 0)))
        return (ax[0], ax[1], ax[2], 0.0)
    c = cross(u, v)
    return qn((c[0], c[1], c[2], 1.0 + d))


# ---------------------------------------------------------------- posing
class Rig:
    def __init__(self, anim):
        self.anim = anim
        skel = anim.get_editor_property("skeleton")
        ref = APE.get_reference_pose(skel)
        self.names = [str(n) for n in APE.get_bone_names(ref)]
        self.parent, self.kids = {}, {n: [] for n in self.names}
        for n in self.names:
            path = [str(p) for p in ABL.find_bone_path_to_root(anim, n)]
            self.parent[n] = path[1] if len(path) > 1 else None
            if self.parent[n]:
                self.kids[self.parent[n]].append(n)
        self.nframes = ABL.get_num_frames(anim)
        self.opts = unreal.AnimPoseEvaluationOptions()
        self.cache = {}

    def desc(self, b):
        out, st = [], list(self.kids[b])
        while st:
            x = st.pop()
            out.append(x)
            st.extend(self.kids[x])
        return out

    def base(self, f):
        f %= self.nframes
        if f not in self.cache:
            pose = APE.get_anim_pose_at_frame(self.anim, f, self.opts)
            q, p = {}, {}
            for n in self.names:
                t = APE.get_bone_pose(pose, n, unreal.AnimPoseSpaces.WORLD)
                q[n] = (t.rotation.x, t.rotation.y, t.rotation.z, t.rotation.w)
                p[n] = (t.translation.x, t.translation.y, t.translation.z)
            self.cache[f] = (q, p)
        q, p = self.cache[f]
        return dict(q), dict(p)

    def rotate(self, q, p, bone, r):
        pivot = p[bone]
        for d in [bone] + self.desc(bone):
            q[d] = qn(qmul(r, q[d]))
            p[d] = add(pivot, qrot(r, sub(p[d], pivot)))

    def aim(self, q, p, bone, child, target):
        self.rotate(q, p, bone, from_to(sub(p[child], p[bone]), sub(target, p[bone])))

    def shift(self, q, p, bone, off):
        for d in [bone] + self.desc(bone):
            p[d] = add(p[d], off)

    def arm(self, q, p, s, elbow, hand, fingers=None):
        self.aim(q, p, "upperarm_" + s, "lowerarm_" + s, elbow)
        self.aim(q, p, "lowerarm_" + s, "hand_" + s, hand)
        if fingers:
            self.aim(q, p, "hand_" + s, "middle_01_" + s, fingers)

    def locals(self, q, p):
        out = {}
        for b in self.names:
            par = self.parent[b]
            if par is None:
                out[b] = (p[b], q[b])
            else:
                ip = qinv(q[par])
                out[b] = (qrot(ip, sub(p[b], p[par])), qn(qmul(ip, q[b])))
        return out


SIDES = (("l", 1.0), ("r", -1.0))  # the mannequin's left is +X, forward is +Y


def clap(rig, q, p, t):
    sep = 2.0 + 13.0 * (0.5 + 0.5 * math.cos(2 * math.pi * t / 0.5))
    for s, g in SIDES:
        S = p["upperarm_" + s]
        h = (g * (5.0 + sep * 0.5), S[1] + 34.0, S[2] - 10.0)
        rig.arm(q, p, s, add(S, (g * 6.0, 20.0, -20.0)), h, add(h, (-g * 4.0, 10.0, 5.0)))


def cheer(rig, q, p, t):
    ph = 2 * math.pi * t / 0.8
    rig.shift(q, p, "pelvis", (0, 0, 11.0 * max(0.0, math.sin(ph))))
    for s, g in SIDES:
        S = p["upperarm_" + s]
        pump = math.sin(ph + (0.0 if g > 0 else 0.4))
        rig.arm(q, p, s, add(S, (g * 16.0, 4.0, 24.0)), add(S, (g * 15.0, 6.0 + 4.0 * pump, 52.0 + 7.0 * pump)))


def despair(rig, q, p, t):
    H = p["head"]
    sway = math.sin(2 * math.pi * t / 3.0)
    for s, g in SIDES:
        S = p["upperarm_" + s]
        rig.arm(q, p, s, add(S, (g * 24.0, 16.0, 14.0)), add(H, (g * 9.0, 2.0 + 2.0 * sway, 8.0)))


def chant(rig, q, p, t):
    pulse = 0.5 + 0.5 * math.sin(2 * math.pi * t / 0.75)
    rig.shift(q, p, "pelvis", (0, 0, 3.0 * pulse))
    for s, g in SIDES:
        S = p["upperarm_" + s]
        rig.arm(q, p, s, add(S, (g * 14.0, 14.0, 8.0 + 10.0 * pulse)), add(S, (g * 12.0, 18.0 + 10.0 * pulse, 30.0 + 28.0 * pulse)))


def boo(rig, q, p, t):
    S = p["upperarm_r"]
    shake = math.sin(2 * math.pi * t / 0.4)
    rig.arm(q, p, "r", add(S, (-8.0, 26.0, -2.0)), add(S, (-4.0, 50.0, 4.0 + 5.0 * shake)))
    S = p["upperarm_l"]
    rig.arm(q, p, "l", add(S, (14.0, 4.0, -22.0)), add(S, (10.0, 14.0, -40.0)))


CLIPS = [("A_Fan_Clap", clap, 3.0), ("A_Fan_Cheer", cheer, 2.4), ("A_Fan_Despair", despair, 3.0),
         ("A_Fan_Chant", chant, 3.0), ("A_Fan_Boo", boo, 2.4)]


def author(rig, name, fn, dur):
    path = "%s/%s" % (OUT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    a = eal.duplicate_asset(BASE, path)
    n = int(round(dur * FPS))
    keys = {b: ([], [], []) for b in rig.names}
    for f in range(n + 1):
        q, p = rig.base(f)
        fn(rig, q, p, f / float(FPS))
        for b, (lp, lq) in rig.locals(q, p).items():
            keys[b][0].append(unreal.Vector(*lp))
            keys[b][1].append(unreal.Quat(*lq))
            keys[b][2].append(unreal.Vector(1, 1, 1))
    c = a.get_editor_property("controller")
    c.open_bracket(unreal.Text("Fan clip"), False)
    c.set_frame_rate(unreal.FrameRate(FPS, 1), False)
    c.set_number_of_frames(unreal.FrameNumber(n), False)
    have = set(str(x) for x in ABL.get_animation_track_names(a))
    for b in rig.names:
        if b not in have:
            c.add_bone_curve(b, False)
        c.set_bone_track_keys(b, keys[b][0], keys[b][1], keys[b][2], False)
    c.close_bracket(False)
    eal.save_loaded_asset(a)
    log.append("%s: %d frames" % (path, ABL.get_num_frames(a)))
    return a


# ---------------------------------------------------------------- bake
COLOR = """
// the bind pose (A-pose, facing +Y, feet at 0): head and forearms skin, short sleeves and torso the shirt, legs trousers
float3 p = LP;
float ax = abs(p.x);
float3 skin = lerp(float3(0.62, 0.42, 0.3), float3(0.14, 0.08, 0.05), Skin);
float3 hair = lerp(float3(0.03, 0.02, 0.015), float3(0.25, 0.16, 0.08), frac(Skin * 7.0));
float3 c = Legs;
if (p.z < 9.0) c = float3(0.03, 0.03, 0.03);
else if (p.z > 96.0) c = Shirt;
if (ax > 30.0 && p.z > 100.0) c = skin;          // forearms and hands
if (p.z > 150.0) c = skin;                       // neck and face
if (p.z > 168.0 && p.y < 4.0) c = hair;          // top and back of the head
return c;"""


def make_material(da):
    path = OUT + "/M_FanAnim"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    m = AT.create_asset("M_FanAnim", OUT, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("use_material_attributes", True)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    lp = MEL.create_material_expression(m, unreal.MaterialExpressionLocalPosition, -1300, 0)
    for prop in ("included_offsets", "include_offsets"):
        try:
            lp.set_editor_property(prop, unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS)
            break
        except Exception:  # noqa: BLE001
            pass
    cu = MEL.create_material_expression(m, unreal.MaterialExpressionCustom, -800, 0)
    cu.set_editor_property("code", COLOR)
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = []
    for n in ("LP", "Shirt", "Legs", "Skin"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    cu.set_editor_property("inputs", ins)
    MEL.connect_material_expressions(lp, "", cu, "LP")
    for name, idx, y in (("Shirt", 4, 150), ("Legs", 7, 270)):
        e = MEL.create_material_expression(m, unreal.MaterialExpressionPerInstanceCustomData3Vector, -1300, y)
        e.set_editor_property("data_index", idx)
        MEL.connect_material_expressions(e, "", cu, name)
    sk = MEL.create_material_expression(m, unreal.MaterialExpressionPerInstanceCustomData, -1300, 390)
    sk.set_editor_property("data_index", 10)
    MEL.connect_material_expressions(sk, "", cu, "Skin")
    mk = MEL.create_material_expression(m, unreal.MaterialExpressionMakeMaterialAttributes, -500, 0)
    MEL.connect_material_expressions(cu, "", mk, "BaseColor")
    r = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -800, 300)
    r.set_editor_property("r", 0.75)
    MEL.connect_material_expressions(r, "", mk, "Roughness")
    fc = MEL.create_material_expression(m, unreal.MaterialExpressionMaterialFunctionCall, -250, 0)
    fc.set_editor_property("material_function", unreal.load_asset(MF))
    try:
        fc.update_from_function_resource()
    except Exception:  # noqa: BLE001
        pass
    try:
        log.append("mf inputs %s" % MEL.get_material_expression_input_names(fc))
    except Exception:  # noqa: BLE001
        pass
    for pin in ("Input", "", "Material Attributes", "MaterialAttributes", "In", "Attributes", "Material"):
        ok = MEL.connect_material_expressions(mk, "", fc, pin)
        if ok:
            log.append("mf input connected via %r" % pin)
            break
    MEL.connect_material_property(fc, "", unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES)
    MEL.recompile_material(m)
    eal.save_loaded_asset(m)
    mi_path = OUT + "/MI_FanAnim"
    if eal.does_asset_exist(mi_path):
        eal.delete_asset(mi_path)
    mi = AT.create_asset("MI_FanAnim", OUT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", m)
    unreal.AnimToTextureBPLibrary.update_material_instance_from_data_asset(da, mi, unreal.MaterialParameterAssociation.GLOBAL_PARAMETER)
    eal.save_loaded_asset(mi)
    sm = unreal.load_asset(OUT + "/SM_FanAnim")
    for i in range(len(sm.static_materials)):  # the mannequin has two sections: both must animate
        sm.set_material(i, mi)
    eal.save_loaded_asset(sm)
    log.append("material " + mi_path)


def bake(anims):
    skm = unreal.load_asset(SKM)
    lods = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).get_lod_count(skm) if hasattr(unreal, "SkeletalMeshEditorSubsystem") else 1
    lod = lods - 1
    sm_path = OUT + "/SM_FanAnim"
    if eal.does_asset_exist(sm_path):
        eal.delete_asset(sm_path)
    sm = unreal.AnimToTextureBPLibrary.convert_skeletal_mesh_to_static_mesh(skm, sm_path, lod)
    # ~20 000 fans: keep each to about 1 400 triangles (the bake binds every vertex to the nearest skeletal triangles,
    # so a reduced mesh animates just the same)
    dm = unreal.DynamicMesh()
    unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(sm, dm, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    so = unreal.GeometryScriptSimplifyMeshOptions()
    unreal.GeometryScript_MeshSimplification.apply_simplify_to_triangle_count(dm, FAN_TRIS, so)
    unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(dm, sm, unreal.GeometryScriptCopyMeshToAssetOptions(), unreal.GeometryScriptMeshWriteLOD())
    log.append("fan mesh reduced to %d triangles" % sm.get_num_triangles(0))
    unreal.AnimToTextureBPLibrary.set_light_map_index(sm, 0, 2, True)
    log.append("static mesh from LOD %d of %d: %s" % (lod, lods, sm.get_path_name() if sm else None))
    tx = {}
    for key, src in (("bone_position_texture", "TX_BonePosition"), ("bone_rotation_texture", "TX_BoneRotation"), ("bone_weight_texture", "TX_BoneWeight")):
        dst = "%s/TX_Fan%s" % (OUT, src[3:])
        if eal.does_asset_exist(dst):
            eal.delete_asset(dst)
        tx[key] = eal.duplicate_asset(PLUGIN_TX + src, dst)
    da_path = OUT + "/DA_FanAnim"
    if eal.does_asset_exist(da_path):
        eal.delete_asset(da_path)
    fac = unreal.DataAssetFactory()
    fac.set_editor_property("data_asset_class", unreal.AnimToTextureDataAsset)
    da = AT.create_asset("DA_FanAnim", OUT, unreal.AnimToTextureDataAsset, fac)
    da.set_editor_property("skeletal_mesh", skm)
    da.set_editor_property("skeletal_lod_index", lod)
    da.set_editor_property("static_mesh", sm)
    da.set_editor_property("mode", unreal.AnimToTextureMode.BONE)
    da.set_editor_property("sample_rate", float(FPS))
    da.set_editor_property("uv_channel", 1)
    try:
        da.set_editor_property("precision", unreal.AnimToTexturePrecision.SIXTEEN_BITS)
    except Exception:  # noqa: BLE001
        pass
    for k, t in tx.items():
        da.set_editor_property(k, t)
    infos = []
    for a in anims:
        i = unreal.AnimToTextureAnimSequenceInfo()
        i.set_editor_property("anim_sequence", a)
        infos.append(i)
    da.set_editor_property("anim_sequences", infos)
    ok = unreal.AnimToTextureBPLibrary.animation_to_texture(da)
    eal.save_loaded_asset(da)
    for t in tx.values():
        eal.save_loaded_asset(t)
    eal.save_loaded_asset(sm)
    ranges = [(x.start_frame, x.end_frame) for x in da.get_editor_property("animations")]
    log.append("bake %s: frames %s, bones %d" % (ok, ranges, da.get_editor_property("num_bones")))
    return da


try:
    if not eal.does_directory_exist(OUT):
        eal.make_directory(OUT)
    base = unreal.load_asset(BASE)
    if os.path.exists(os.path.join(D, "crowd_bake_only.flag")):
        made = [unreal.load_asset("%s/%s" % (OUT, n)) for n, _, _ in CLIPS]
    else:
        rig = Rig(base)
        made = [author(rig, n, f, d) for n, f, d in CLIPS]
    idle2 = unreal.load_asset(IDLE2) or base
    if os.path.exists(os.path.join(D, "crowd_material_only.flag")):
        da = unreal.load_asset(OUT + "/DA_FanAnim")
    else:
        da = bake([base, idle2] + made)
    make_material(da)
    log.append("ALL DONE")
except Exception:  # noqa: BLE001
    log.append(traceback.format_exc())
open(os.path.join(D, "make_crowd_anims.log"), "w").write("\n".join(str(x) for x in log) + "\n")
