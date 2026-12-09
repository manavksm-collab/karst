"""Editor Python: the goalkeeper clip set, authored on the UE5 mannequin (Manny skeleton) over the idle,
posed with two-bone IK (arms and legs reach targets in component space; feet stay flat).
  A_GK_Set        set position: knees bent, weight forward, hands out at waist height (held)
  A_GK_DiveHigh   load, spring, both arms full stretch overhead, then gather to the chest
  A_GK_DiveLow    as above, the arms reach forward and down along the ground line
  A_GK_CatchChest arms meet the ball in front and cradle it into the chest
  A_GK_CatchHigh  a hop with both hands up, then the ball comes down into the chest
  A_GK_Scoop      bend and kneel to scoop a low ball, then up with it to the chest
The match rolls the body sideways in a dive (AFootiePlayer::ApplyBodyRoll), so "overhead" here reads as
reaching towards the ball. Mannequin component space: +X left, +Y forward, +Z up, cm.
Log: make_gk_anims.log in the project's Saved folder."""
import math
import os
import traceback

import unreal

OUT = "/Game/Mocap/Mannequin"
BASE = "/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle"
FPS = 30
APE = unreal.AnimPoseExtensions
ABL = unreal.AnimationLibrary
eal = unreal.EditorAssetLibrary
log = []
LOG = os.path.join(unreal.Paths.project_saved_dir(), "make_gk_anims.log")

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



def lerp(a, b, t): return tuple(x + (y - x) * t for x, y in zip(a, b))
def length(a): return math.sqrt(dot(a, a))
def smooth(t): t = max(0.0, min(1.0, t)); return t * t * (3 - 2 * t)


def track(keys, t):
    """keys: [(time, value or tuple)], smoothstep between keys, held outside."""
    if t <= keys[0][0]: return keys[0][1]
    for (t0, v0), (t1, v1) in zip(keys, keys[1:]):
        if t <= t1:
            k = smooth((t - t0) / (t1 - t0))
            return v0 + (v1 - v0) * k if not isinstance(v0, tuple) else lerp(v0, v1, k)
    return keys[-1][1]


def knee(H, F, a, b, pole):
    d = max(1e-3, min(length(sub(F, H)), a + b - 0.5))
    ax = norm(sub(F, H))
    x = (a * a - b * b + d * d) / (2 * d)
    h = math.sqrt(max(a * a - x * x, 0.0))
    pp = norm(sub(pole, mul(ax, dot(pole, ax))))
    return add(add(H, mul(ax, x)), mul(pp, h))


class Rig2(Rig):
    def lean(self, q, p, deg):
        a = math.radians(deg)
        self.rotate(q, p, "spine_01", from_to((0, 0, 1), (0, math.sin(a), math.cos(a))))

    def leg(self, q, p, s, foot, pole=(0, 1, 0)):
        th, ca, fo = "thigh_" + s, "calf_" + s, "foot_" + s
        keep = q[fo]
        a, b = length(sub(p[ca], p[th])), length(sub(p[fo], p[ca]))
        K = knee(p[th], foot, a, b, pole)
        self.aim(q, p, th, ca, K)
        self.aim(q, p, ca, fo, foot)
        self.rotate(q, p, fo, qn(qmul(keep, qinv(q[fo]))))

    def arm_ik(self, q, p, s, hand, pole):
        ua, la, ha = "upperarm_" + s, "lowerarm_" + s, "hand_" + s
        a, b = length(sub(p[la], p[ua])), length(sub(p[ha], p[la]))
        E = knee(p[ua], hand, a, b, pole)
        self.aim(q, p, ua, la, E)
        self.aim(q, p, la, ha, hand)

    def body(self, q, p, crouch=0.0, lean=0.0, wide=0.0, lift=0.0, tuck=0.0):
        """crouch: pelvis down (feet planted); lift: whole body up (a hop); wide: feet out; tuck: feet up and in."""
        feet = {s: p["foot_" + s] for s, _ in SIDES}
        self.shift(q, p, "pelvis", (0, 0, lift - crouch))
        for s, g in SIDES:
            F = add(feet[s], (g * wide, tuck * 0.6, lift + tuck))
            self.leg(q, p, s, F)
        if lean:
            self.lean(q, p, lean)

    def hands(self, q, p, targets, w):
        """targets: {side: absolute hand target}; w blends from the idle's own hands."""
        if w <= 0: return
        for s, g in SIDES:
            H0 = p["hand_" + s]
            self.arm_ik(q, p, s, lerp(H0, targets[s], w), (g * 1.0, -0.3, -0.6))


SIDES = (("l", 1.0), ("r", -1.0))


def shoulder(p, s): return p["upperarm_" + s]


def gk_set(rig, q, p, t):
    k = track([(0, 0.0), (0.16, 1.0)], t)
    rig.body(q, p, crouch=16 * k, lean=16 * k, wide=9 * k)
    rig.hands(q, p, {s: add(shoulder(p, s), (g * 15, 40, -30)) for s, g in SIDES}, k)


def dive(high):
    def fn(rig, q, p, t):
        crouch = track([(0, 0.0), (0.08, 12.0), (0.22, 0.0)], t)
        tuck = track([(0, 0.0), (0.85, 0.0), (1.1, 22.0)], t)
        rig.body(q, p, crouch=crouch, lean=track([(0, 0.0), (0.08, 10.0), (0.25, -4.0), (0.85, -4.0), (1.1, 12.0)], t), tuck=tuck)
        reach = track([(0.04, 0.0), (0.24, 1.0), (0.85, 1.0), (1.12, 0.0)], t)
        gather = track([(0.85, 0.0), (1.12, 1.0)], t)
        T = {}
        for s, g in SIDES:
            S = shoulder(p, s)
            over = add(S, (g * 6, 18, 62)) if high else add(S, (g * 9, 40, 50))
            chest = add(p["spine_05"], (g * 9, 26, -4))
            T[s] = lerp(over, chest, gather) if gather > 0 else over
        rig.hands(q, p, T, max(reach, gather))
    return fn


def catch_chest(rig, q, p, t):
    rig.body(q, p, crouch=track([(0, 0.0), (0.15, 8.0), (0.7, 4.0)], t), lean=track([(0, 0.0), (0.15, 14.0), (0.6, 6.0)], t))
    meet = {s: add(p["spine_05"], (g * 11, 46, -18)) for s, g in SIDES}
    cradle = {s: add(p["spine_05"], (g * 8, 22, -6)) for s, g in SIDES}
    k = track([(0.12, 0.0), (0.42, 1.0)], t)
    rig.hands(q, p, {s: lerp(meet[s], cradle[s], k) for s, _ in SIDES}, track([(0, 0.0), (0.12, 1.0)], t))


def catch_high(rig, q, p, t):
    rig.body(q, p, crouch=track([(0, 0.0), (0.1, 10.0), (0.2, 0.0), (0.55, 0.0), (0.65, 8.0), (0.85, 2.0)], t),
             lift=track([(0.12, 0.0), (0.3, 16.0), (0.45, 16.0), (0.6, 0.0)], t), lean=track([(0, 0.0), (0.3, -3.0), (0.7, 8.0)], t))
    up = {s: add(shoulder(p, s), (g * 7, 24, 60)) for s, g in SIDES}
    cradle = {s: add(p["spine_05"], (g * 8, 22, -6)) for s, g in SIDES}
    k = track([(0.42, 0.0), (0.72, 1.0)], t)
    rig.hands(q, p, {s: lerp(up[s], cradle[s], k) for s, _ in SIDES}, track([(0, 0.0), (0.2, 1.0)], t))


def scoop(rig, q, p, t):
    rig.body(q, p, crouch=track([(0, 0.0), (0.22, 34.0), (0.5, 34.0), (0.8, 8.0)], t), lean=track([(0, 0.0), (0.22, 48.0), (0.5, 40.0), (0.8, 12.0)], t), wide=4)
    low = {s: (g * 9, 52, 14) for s, g in SIDES}
    cradle = {s: add(p["spine_05"], (g * 8, 22, -6)) for s, g in SIDES}
    k = track([(0.4, 0.0), (0.75, 1.0)], t)
    rig.hands(q, p, {s: lerp(low[s], cradle[s], k) for s, _ in SIDES}, track([(0, 0.0), (0.2, 1.0)], t))


CLIPS = [("A_GK_Set", gk_set, 0.6), ("A_GK_DiveHigh", dive(True), 1.35), ("A_GK_DiveLow", dive(False), 1.35),
         ("A_GK_CatchChest", catch_chest, 0.8), ("A_GK_CatchHigh", catch_high, 0.9), ("A_GK_Scoop", scoop, 0.9)]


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
    c.open_bracket(unreal.Text("GK clip"), False)
    c.set_frame_rate(unreal.FrameRate(FPS, 1), False)
    c.set_number_of_frames(unreal.FrameNumber(n), False)
    have = set(str(x) for x in ABL.get_animation_track_names(a))
    for b in rig.names:
        if b not in have:
            c.add_bone_curve(b, False)
        c.set_bone_track_keys(b, keys[b][0], keys[b][1], keys[b][2], False)
    c.close_bracket(False)
    eal.save_loaded_asset(a)
    # check: where the hands and pelvis ended up mid-clip
    pose = APE.get_anim_pose_at_time(a, dur * 0.45, unreal.AnimPoseEvaluationOptions())
    hp = lambda b: APE.get_bone_pose(pose, b, unreal.AnimPoseSpaces.WORLD).translation
    log.append("%s: %d frames  hand_l=(%.0f,%.0f,%.0f) pelvis z=%.0f foot_r z=%.0f" % (path, ABL.get_num_frames(a), hp("hand_l").x, hp("hand_l").y, hp("hand_l").z, hp("pelvis").z, hp("foot_r").z))


def main():
    base = unreal.load_asset(BASE)
    rig = Rig2(base)
    for name, fn, dur in CLIPS:
        author(rig, name, fn, dur)


try:
    main()
except Exception:  # noqa: BLE001
    log.append(traceback.format_exc())
finally:
    with open(LOG, "w") as f:
        f.write("\n".join(log) + "\n")
