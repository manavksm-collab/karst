"""Editor Python: import the kit graphics drawn by make_kit_textures.ps1 into /Game/Footie/Kits.

Reads the PNGs from ue5/Kits (next to this Tools folder), or from the folder in FOOTIE_KIT_TEXTURES.
Number, name and sponsor atlases are masks (linear, clamped); crests are colour with alpha; the jersey mesh
is a normal map that tiles."""
import os
import traceback

import unreal

D = os.path.dirname(os.path.abspath(__file__))
SRC = os.environ.get("FOOTIE_KIT_TEXTURES", os.path.join(os.path.dirname(D), "Kits"))
DST = "/Game/Footie/Kits"
TC = unreal.TextureCompressionSettings
SETTINGS = {  # name: (compression, sRGB, clamp)
    "T_KitDigits": (TC.TC_MASKS, False, True),
    "T_KitNames": (TC.TC_MASKS, False, True),
    "T_KitSponsors": (TC.TC_MASKS, False, True),
    "T_KitCrests": (TC.TC_DEFAULT, True, True),
    "T_JerseyMesh_N": (TC.TC_NORMALMAP, False, False),
}
out = []
try:
    tasks = []
    for name in SETTINGS:
        t = unreal.AssetImportTask()
        t.filename = os.path.join(SRC, name + ".png")
        t.destination_path = DST
        t.automated = True
        t.replace_existing = True
        t.save = False
        tasks.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for name, (comp, srgb, clamp) in SETTINGS.items():
        tex = unreal.load_asset("%s/%s" % (DST, name))
        if not tex:
            out.append("missing %s" % name)
            continue
        tex.set_editor_property("compression_settings", comp)
        tex.set_editor_property("srgb", srgb)
        if clamp:
            tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
            tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
        unreal.EditorAssetLibrary.save_loaded_asset(tex)
        out.append("imported %s" % name)
except Exception:  # noqa: BLE001
    out.append(traceback.format_exc())
open(os.path.join(D, "import_kit_textures.log"), "w").write("\n".join(out) + "\n")
