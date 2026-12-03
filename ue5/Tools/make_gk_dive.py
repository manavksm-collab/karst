"""Author /Game/Mocap/Mannequin/A_GK_Dive: the mannequin idle with both arms swung overhead
(straight, slightly forward) within 0.12 s and held. The match rolls the body sideways in flight,
so overhead arms read as a full-stretch dive. Also bakes a frame to a static mesh for a visual check."""
import math
import os
import traceback

import unreal

D = unreal.Paths.project_saved_dir()
LOG = os.path.join(D, "make_dive.log")
SRC = "/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"
DST = "/Game/Mocap/Mannequin/A_GK_Dive"
FRAMES = 30  # 1 s at 30 fps
CHAIN = ["root", "pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05"]
lines = []
AL = unreal.AnimationLibrary
eal = unreal.EditorAssetLibrary


def log(m):
    lines.append(str(m))


# ---- quaternion helpers (x, y, z, w), Hamilton product, same convention as FQuat
def q(t):
    r = t.rotation
    return (r.x, r.y, r.z, r.w)


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by,
            aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def qinv(a):
    return (-a[0], -a[1], -a[2], a[3])


def qrot(a, v):
    p = qmul(qmul(a, (v[0], v[1], v[2], 0.0)), qinv(a))
    return (p[0], p[1], p[2])


def norm(v):
    l = math.sqrt(sum(c * c for c in v)) or 1.0
    return tuple(c / l for c in v)


def qnorm(a):
    l = math.sqrt(sum(c * c for c in a)) or 1.0
    return tuple(c / l for c in a)


def between(a, b):
    a, b = norm(a), norm(b)
    c = (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
    d = sum(x * y for x, y in zip(a, b))
    return qnorm((c[0], c[1], c[2], 1.0 + d))


def nlerp(a, b, t):
    if sum(x * y for x, y in zip(a, b)) < 0:
        b = tuple(-x for x in b)
    return qnorm(tuple(x + (y - x) * t for x, y in zip(a, b)))


def vec(t):
    v = t.translation
    return (v.x, v.y, v.z)


def main():
    if eal.does_asset_exist(DST):
        eal.delete_asset(DST)
    a = eal.duplicate_asset(SRC, DST)
    ctrl = a.controller
    fr = None
    log("dup ok, frames=%d len=%.2f rate=%s" % (AL.get_num_frames(a), a.get_play_length(), fr))
    ctrl.open_bracket(unreal.Text("Make dive"), False)
    try:
        ctrl.set_number_of_frames(unreal.FrameNumber(FRAMES), False)
    except Exception as e:  # noqa: BLE001
        log("set_number_of_frames: %s" % e)
    n = AL.get_num_frames(a)
    log("frames now %d len %.2f" % (n, a.get_play_length()))
    bones = {}
    for side in ("l", "r"):
        bones[side] = ["clavicle_" + side, "upperarm_" + side, "lowerarm_" + side, "hand_" + side]
    keys = {}  # bone -> (pos, rot, scale)
    for f in range(n + 1):
        t = f / float(n)
        names = CHAIN + bones["l"] + bones["r"]
        P = dict(zip(names, AL.get_bone_poses_for_frame(a, names, f, False)))
        # component rotation of spine_05
        qc = (0.0, 0.0, 0.0, 1.0)
        pc = (0.0, 0.0, 0.0)
        for b in CHAIN:
            pc = tuple(x + y for x, y in zip(pc, qrot(qc, vec(P[b]))))
            qc = qmul(qc, q(P[b]))
        for side in ("l", "r"):
            cl, ua, la, ha = bones[side]
            q_cl = qmul(qc, q(P[cl]))
            p_cl = tuple(x + y for x, y in zip(pc, qrot(qc, vec(P[cl]))))
            out = 1.0 if p_cl[0] > 0 else -1.0  # which side of the body (component X)
            want = norm((out * 0.28, 0.18, 1.0))  # overhead, a little out and forward (+Y)
            q_ua = qmul(q_cl, q(P[ua]))
            axis = norm(vec(P[la]))  # bone axis = direction to the child
            q_ua2 = qmul(between(qrot(q_ua, axis), want), q_ua)
            q_la = qmul(q_ua2, q(P[la]))
            axis2 = norm(vec(P[ha]))
            q_la2 = qmul(between(qrot(q_la, axis2), want), q_la)
            new_ua = qmul(qinv(q_cl), q_ua2)
            new_la = qmul(qinv(q_ua2), q_la2)
            k = min(1.0, t * n / 30.0 / 0.12) if n else 1.0  # reach overhead within 0.12 s
            for bone, newq in ((ua, new_ua), (la, new_la)):
                blended = nlerp(q(P[bone]), newq, k)
                pos, rot, scl = keys.setdefault(bone, ([], [], []))
                pos.append(P[bone].translation)
                rot.append(unreal.Quat(*blended))
                scl.append(P[bone].scale3d)
            if f == n // 2:
                log("%s side=%+.0f arm axis before=%s want=%s" % (side, out, tuple(round(c, 2) for c in qrot(q_ua, axis)), tuple(round(c, 2) for c in want)))
    for bone, (pos, rot, scl) in keys.items():
        ctrl.set_bone_track_keys(bone, pos, rot, scl, False)
    ctrl.close_bracket(False)
    eal.save_loaded_asset(a)
    log("saved %s len %.2f" % (DST, a.get_play_length()))
    # visual check: bake the mid frame
    manny = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
    sm = unreal.FootieCrowdBaker.bake_posed_mesh(manny, a, 0.5, "/Game/Footie/Debug/SM_DiveCheck", False)
    log("baked check %s" % (sm.get_path_name() if sm else None))


try:
    main()
except Exception:  # noqa: BLE001
    log(traceback.format_exc())
finally:
    with open(LOG, "w") as f:
        f.write("\n".join(lines) + "\n")
