"""Bake left-footed copies (<name>_L) of the kick clips by mirroring them across the body's left-right plane.

Run in the editor (Tools > Execute Python Script). For every frame the pose is taken in component space,
reflected across X = 0 (the UE5 mannequin faces +Y, so X is its left-right axis), and each bone takes the
reflected pose of its partner (thigh_l <-> thigh_r ...). A per-bone correction from the reference pose keeps
each bone's own axes, so the result is a proper rotation on the target bone. Results go to Saved/mirror_kicks.log.
"""
import os
import traceback

import unreal

FOLDER = "/Game/Mocap/Mannequin"
CLIPS = ["A_Kick_Pass", "A_Kick_Shot", "A_Kick_Power", "A_Kick_Cross", "A_Kick_Through", "A_Kick_Clear"]
LOG = os.path.join(unreal.Paths.project_saved_dir(), "mirror_kicks.log")
lines = []
APE = unreal.AnimPoseExtensions
ABL = unreal.AnimationLibrary


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by,
            aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def qinv(q):
    return (-q[0], -q[1], -q[2], q[3])


def qrot(q, v):
    p = qmul(qmul(q, (v[0], v[1], v[2], 0.0)), qinv(q))
    return (p[0], p[1], p[2])


def qnorm(q):
    n = sum(c * c for c in q) ** 0.5 or 1.0
    return tuple(c / n for c in q)


def mirror_q(q):  # reflection across the X = 0 plane, as a rotation
    return (q[0], -q[1], -q[2], q[3])


def tq(t):
    r = t.rotation
    return (r.x, r.y, r.z, r.w)


def tp(t):
    v = t.translation
    return (v.x, v.y, v.z)


def partner(name, names):
    n = str(name)
    for a, b in (("_l", "_r"), ("_r", "_l")):
        if n.endswith(a) and (n[:-2] + b) in names:
            return n[:-2] + b
    return n


def mirror_clip(src_path, dst_path):
    src = unreal.load_asset(src_path)
    if not src:
        lines.append("missing " + src_path)
        return
    skel = src.get_editor_property("skeleton")
    ref = APE.get_reference_pose(skel)
    names = [str(n) for n in APE.get_bone_names(ref)]
    nameset = set(names)
    parent = {}
    for n in names:
        path = [str(p) for p in ABL.find_bone_path_to_root(src, n)]
        parent[n] = path[1] if len(path) > 1 else None
    ws = unreal.AnimPoseSpaces.WORLD
    ref_cs = {n: APE.get_bone_pose(ref, n, ws) for n in names}
    # constant per-bone correction: q_b = m(q_a) * m(qref_a)^-1 * qref_b
    corr = {}
    for b in names:
        a = partner(b, nameset)
        corr[b] = qmul(qinv(mirror_q(tq(ref_cs[a]))), tq(ref_cs[b]))

    if unreal.EditorAssetLibrary.does_asset_exist(dst_path):
        unreal.EditorAssetLibrary.delete_asset(dst_path)
    dst = unreal.EditorAssetLibrary.duplicate_asset(src_path, dst_path)
    nframes = ABL.get_num_frames(src)
    opts = unreal.AnimPoseEvaluationOptions()
    opts.set_editor_property("extract_root_motion", False)
    keys = {n: ([], [], []) for n in names}
    for f in range(nframes):
        pose = APE.get_anim_pose_at_frame(src, f, opts)
        cs = {n: APE.get_bone_pose(pose, n, ws) for n in names}
        mq, mp = {}, {}
        for b in names:
            a = partner(b, nameset)
            ta = cs[a]
            mq[b] = qnorm(qmul(mirror_q(tq(ta)), corr[b]))
            p = tp(ta)
            mp[b] = (-p[0], p[1], p[2])
        for b in names:
            par = parent[b]
            if par is None:
                lq, lp = mq[b], mp[b]
            else:
                ip = qinv(mq[par])
                lq = qnorm(qmul(ip, mq[b]))
                d = (mp[b][0] - mp[par][0], mp[b][1] - mp[par][1], mp[b][2] - mp[par][2])
                lp = qrot(ip, d)
            s = cs[partner(b, nameset)].scale3d
            keys[b][0].append(unreal.Vector(*lp))
            keys[b][1].append(unreal.Quat(*lq))
            keys[b][2].append(unreal.Vector(s.x, s.y, s.z))
    ctrl = dst.get_editor_property("controller")
    ctrl.open_bracket(unreal.Text("Mirror kick"), False)
    have = set(str(n) for n in ABL.get_animation_track_names(dst))
    for b in names:
        if b not in have:
            ctrl.add_bone_curve(b, False)
        ctrl.set_bone_track_keys(b, keys[b][0], keys[b][1], keys[b][2], False)
    ctrl.close_bracket(False)
    unreal.EditorAssetLibrary.save_loaded_asset(dst)
    lines.append("%s -> %s (%d frames, %d bones)" % (src_path, dst_path, nframes, len(names)))


try:
    for c in CLIPS:
        mirror_clip("%s/%s" % (FOLDER, c), "%s/%s_L" % (FOLDER, c))
except Exception:  # noqa: BLE001
    lines.append(traceback.format_exc())
finally:
    with open(LOG, "w") as fh:
        fh.write("\n".join(lines) + "\n")
