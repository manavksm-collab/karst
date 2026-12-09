"""Editor Python: make the IK foot and hand bones follow the real limbs in FOOTie's own clips.
The motion-matching rig's leg IK pulls each foot to its ik_foot_l / ik_foot_r bone. Retargeted mocap
(kicks, header) and the authored keeper clips never keyed those bones, so they sat at the reference pose
and glued the kicking foot to the floor mid-strike. This keys them, every frame, onto foot_l / foot_r
(and ik_hand_l / ik_hand_r onto the hands), in the space of their parents.
Log: fix_ik_bones.log in the project's Saved folder."""
import os
import traceback

import unreal

APE = unreal.AnimPoseExtensions
ABL = unreal.AnimationLibrary
eal = unreal.EditorAssetLibrary
DIR = "/Game/Mocap/Mannequin"
PAIRS = [("ik_foot_l", "foot_l"), ("ik_foot_r", "foot_r"), ("ik_hand_l", "hand_l"), ("ik_hand_r", "hand_r")]
log = []


def fix(path):
    a = unreal.load_asset(path)
    if not a:
        return
    skel = a.get_editor_property("skeleton")
    names = set(str(n) for n in APE.get_bone_names(APE.get_reference_pose(skel)))
    pairs = [(ik, b) for ik, b in PAIRS if ik in names and b in names]
    n = ABL.get_num_frames(a)
    opts = unreal.AnimPoseEvaluationOptions()
    keys = {ik: ([], [], []) for ik, _ in pairs}
    for f in range(n + 1):
        pose = APE.get_anim_pose_at_frame(a, f, opts)
        for ik, b in pairs:
            parent = str(ABL.find_bone_path_to_root(a, ik)[1])
            W = APE.get_bone_pose(pose, b, unreal.AnimPoseSpaces.WORLD)
            P = APE.get_bone_pose(pose, parent, unreal.AnimPoseSpaces.WORLD)
            L = W.multiply(P.inverse())  # child in parent space (UE: Child * Parent^-1)
            keys[ik][0].append(L.translation)
            keys[ik][1].append(L.rotation)
            keys[ik][2].append(unreal.Vector(1, 1, 1))
    c = a.get_editor_property("controller")
    c.open_bracket(unreal.Text("IK bones follow the limbs"), False)
    have = set(str(x) for x in ABL.get_animation_track_names(a))
    for ik, _ in pairs:
        if ik not in have:
            c.add_bone_curve(ik, False)
        c.set_bone_track_keys(ik, keys[ik][0], keys[ik][1], keys[ik][2], False)
    c.close_bracket(False)
    eal.save_loaded_asset(a)
    # check: ik foot and foot coincide at the clip's middle
    pose = APE.get_anim_pose_at_frame(a, n // 2, opts)
    d = (APE.get_bone_pose(pose, "ik_foot_r", unreal.AnimPoseSpaces.WORLD).translation - APE.get_bone_pose(pose, "foot_r", unreal.AnimPoseSpaces.WORLD).translation).length()
    log.append("%s: %d frames, %d IK bones keyed, mid-clip ik_foot_r to foot_r %.2f cm" % (path, n, len(pairs), d))


def main():
    for ad in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(DIR, False):
        if str(ad.asset_class_path.asset_name) == "AnimSequence":
            fix(str(ad.package_name))


try:
    main()
except Exception:  # noqa: BLE001
    log.append(traceback.format_exc())
finally:
    with open(os.path.join(unreal.Paths.project_saved_dir(), "fix_ik_bones.log"), "w") as fh:
        fh.write("\n".join(log) + "\n")
