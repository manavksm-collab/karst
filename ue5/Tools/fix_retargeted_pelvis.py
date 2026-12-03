"""Repair the pelvis translation of the retargeted CMU clips.

The CMU FBX translation tracks are in metres while the retargeter treats the source as
centimetres, so the mannequin pelvis lands ~96 m up and ~1 m off to the side (wherever
the actor stood in the capture volume). Rotations are fine. For each clip:
  z  := z * s, with s chosen so the first frame's pelvis height matches the mannequin's
  xy := ref_xy + soft_clamp((xy - xy(anchor)) * s), anchor = contact frame (kicks, header)
        or the clip average (locomotion loops), so the body stays over the capsule.
"""
import math
import os
import traceback

import unreal

D = unreal.Paths.project_saved_dir()
LOG = os.path.join(D, "fix_pelvis.log")
OUT = "/Game/Mocap/Mannequin"
CLIPS = {  # name: anchor time (s) or None = average
    "A_Kick_Pass": 0.8, "A_Kick_Shot": 0.8, "A_Kick_Power": 0.8, "A_Kick_Cross": 0.8,
    "A_Kick_Through": 0.8, "A_Kick_Clear": 0.8, "A_Jump_Header": 1.8,
    "A_Idle": None, "A_Walk": None, "A_Jog": None, "A_Run": None, "A_Sprint": None,
}
REF = unreal.Vector(1.7, -1.3, 93.8)  # mannequin pelvis (MM_Idle first frame)
LIMIT = 35.0                           # cm of horizontal sway allowed either side
lines = []
AL = unreal.AnimationLibrary


def log(m):
    lines.append(str(m))


def soft(v):
    return LIMIT * math.tanh(v / LIMIT)


def fix(name, anchor):
    a = unreal.load_asset("%s/%s" % (OUT, name))
    n = AL.get_num_frames(a)
    poses = [AL.get_bone_poses_for_frame(a, ["pelvis"], f, False)[0] for f in range(n + 1)]
    z0 = poses[0].translation.z
    if abs(z0) < 300:  # already sane (fixed before)
        log("%s: already ok (z0=%.1f)" % (name, z0))
        return
    s = REF.z / z0
    if anchor is None:
        ax = sum(p.translation.x for p in poses) / len(poses)
        ay = sum(p.translation.y for p in poses) / len(poses)
    else:
        k = min(n, max(0, int(round(anchor / a.get_play_length() * n))))
        ax, ay = poses[k].translation.x, poses[k].translation.y
    pos, rot, scl = [], [], []
    for p in poses:
        t = p.translation
        pos.append(unreal.Vector(REF.x + soft((t.x - ax) * s), REF.y + soft((t.y - ay) * s), t.z * s))
        rot.append(p.rotation)
        scl.append(p.scale3d)
    ctrl = a.controller
    ctrl.open_bracket(unreal.Text("Fix pelvis"), False)
    ctrl.set_bone_track_keys("pelvis", pos, rot, scl, False)
    ctrl.close_bracket(False)
    chk = AL.get_bone_poses_for_frame(a, ["pelvis"], 0, False)[0].translation
    zs = [q.z for q in pos]
    log("%s: frames=%d scale=%.5f z %.1f..%.1f first=%s" % (name, n + 1, s, min(zs), max(zs), chk))
    unreal.EditorAssetLibrary.save_loaded_asset(a)


try:
    for c, anc in CLIPS.items():
        try:
            fix(c, anc)
        except Exception:  # noqa: BLE001
            log("%s failed:\n%s" % (c, traceback.format_exc()))
except Exception:  # noqa: BLE001
    log(traceback.format_exc())
finally:
    with open(LOG, "w") as f:
        f.write("\n".join(lines) + "\n")
