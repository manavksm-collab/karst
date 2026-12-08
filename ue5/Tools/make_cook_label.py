"""Editor Python: /Game/Footie/Cook/PAL_RuntimeLoaded, a Primary Asset Label (always cooked) listing the assets the game
loads by path at runtime, mainly the Game Animation Sample's motion-matching graph and mannequin. The cooker follows them
to every chooser table, pose database and animation they use. Log: make_cook_label.log next to this script."""
import os
import traceback

import unreal

D = os.path.dirname(os.path.abspath(__file__))
ASSETS = [
    "/Game/Blueprints/SandboxCharacter_CMC_ABP",
    "/Game/Blueprints/RetargetedCharacters/ABP_GenericRetarget",
    "/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin",
    "/Game/Characters/UE5_Mannequins/Meshes/SKM_Manny_Simple",
    "/Game/Characters/UE5_Mannequins/Rigs/RTG_UEFN_to_UE5_Mannequin",
]
log = []
try:
    eal = unreal.EditorAssetLibrary
    path = "/Game/Footie/Cook/PAL_RuntimeLoaded"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    fac = unreal.DataAssetFactory()
    fac.set_editor_property("data_asset_class", unreal.PrimaryAssetLabel)
    label = unreal.AssetToolsHelpers.get_asset_tools().create_asset("PAL_RuntimeLoaded", "/Game/Footie/Cook", unreal.PrimaryAssetLabel, fac)
    objs = []
    for a in ASSETS:
        o = unreal.load_asset(a)
        log.append("%s %s" % (a, "ok" if o else "MISSING"))
        if o:
            objs.append(o)
    label.set_editor_property("explicit_assets", objs)
    rules = label.get_editor_property("rules")
    rules.set_editor_property("cook_rule", unreal.PrimaryAssetCookRule.ALWAYS_COOK)
    rules.set_editor_property("priority", 1)
    label.set_editor_property("rules", rules)
    label.set_editor_property("label_assets_in_my_directory", False)
    eal.save_loaded_asset(label)
    log.append("label saved")
except Exception:  # noqa: BLE001
    log.append(traceback.format_exc())
open(os.path.join(D, "make_cook_label.log"), "w").write("\n".join(log) + "\n")
