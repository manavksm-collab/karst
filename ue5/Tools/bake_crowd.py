"""Bake posed mannequins into Nanite static meshes for the crowd, and make the crowd materials."""
import os
import traceback

import unreal

D = unreal.Paths.project_saved_dir()
LOG = os.path.join(D, "make_crowd.log")
OUT = "/Game/Footie/Crowd"
lines = []
eal = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary


def log(m):
    lines.append(str(m))


def anim(path):
    a = unreal.load_asset(path)
    if not a:
        log("missing anim " + path)
    return a


def make_mat(name, index):
    path = "%s/%s" % (OUT, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    m = tools.create_asset(name, OUT, unreal.Material, unreal.MaterialFactoryNew())
    e = MEL.create_material_expression(m, unreal.MaterialExpressionPerInstanceCustomData3Vector, -400, 0)
    e.set_editor_property("data_index", index)
    MEL.connect_material_property(e, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 200)
    r.set_editor_property("r", 0.65)
    MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("used_with_nanite", True)
    MEL.recompile_material(m)
    eal.save_loaded_asset(m)
    log("material %s index %d" % (path, index))


def main():
    if not eal.does_directory_exist(OUT):
        eal.make_directory(OUT)
    unarmed = "/Game/Characters/Mannequins/Anims/Unarmed"
    log("unarmed anims: %s" % [a.split(".")[-1] for a in eal.list_assets(unarmed, True, False)])
    manny = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
    quinn = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple")
    idle = anim(unarmed + "/MM_Idle")
    cmu_idle = anim("/Game/Mocap/Mannequin/A_Idle")
    header = anim("/Game/Mocap/Mannequin/A_Jump_Header")
    fall = anim(unarmed + "/Jump/MM_Fall_Loop") or anim(unarmed + "/MM_Fall_Loop")
    poses = [
        ("SM_Fan_Idle0", manny, idle, 0.0),
        ("SM_Fan_Idle1", quinn, idle, 1.2),
        ("SM_Fan_Idle2", manny, cmu_idle, 1.5),
        ("SM_Fan_Idle3", quinn, cmu_idle, 0.4),
        ("SM_Fan_Cheer", manny, fall or header, 0.3 if fall else 1.8),
    ]
    for name, mesh, a, t in poses:
        sm = unreal.FootieCrowdBaker.bake_posed_mesh(mesh, a, t, "%s/%s" % (OUT, name), True)
        if sm:
            b = sm.get_bounds()
            log("%s from %s @%.2f: tris? mats=%d bounds=%s nanite=%s" % (name, a.get_name() if a else None, t,
                len(sm.static_materials), b.box_extent, sm.get_editor_property("nanite_settings").enabled))
        else:
            log("%s FAILED" % name)
    make_mat("M_CrowdShirt", 0)
    make_mat("M_CrowdSecond", 3)


try:
    main()
except Exception:  # noqa: BLE001
    log(traceback.format_exc())
finally:
    with open(LOG, "w") as f:
        f.write("\n".join(lines) + "\n")
