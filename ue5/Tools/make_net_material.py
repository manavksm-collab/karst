"""Create /Game/Footie/Stadium/M_Net: a two-sided masked goal-net material.
A Custom node draws a world-space mesh grid (12 cm cells) on the plane each face lies in."""
import os
import traceback

import unreal

D = unreal.Paths.project_saved_dir()
LOG = os.path.join(D, "make_net_mat.log")
OUT = "/Game/Footie/Stadium"
MEL = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
lines = []

CODE = """
float3 n = abs(Nrm);
float2 p = (n.x >= n.y && n.x >= n.z) ? WP.yz : ((n.y >= n.z) ? WP.xz : WP.xy);
float2 g = frac(p / Cell);
float2 d = min(g, 1.0 - g);
return (min(d.x, d.y) < Width) ? 1.0 : 0.0;
"""


def main():
    if not eal.does_directory_exist(OUT):
        eal.make_directory(OUT)
    path = OUT + "/M_Net"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_Net", OUT, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("opacity_mask_clip_value", 0.5)
    m.set_editor_property("used_with_procedural_meshes", True) if hasattr(m, "used_with_procedural_meshes") else None

    wp = MEL.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -900, 0)
    nrm = MEL.create_material_expression(m, unreal.MaterialExpressionVertexNormalWS, -900, 150)
    cell = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -900, 300)
    cell.set_editor_property("r", 12.0)
    width = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -900, 400)
    width.set_editor_property("r", 0.075)
    cus = MEL.create_material_expression(m, unreal.MaterialExpressionCustom, -500, 150)
    cus.set_editor_property("code", CODE)
    cus.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    ins = []
    for nm in ("WP", "Nrm", "Cell", "Width"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", nm)
        ins.append(ci)
    cus.set_editor_property("inputs", ins)
    MEL.connect_material_expressions(wp, "", cus, "WP")
    MEL.connect_material_expressions(nrm, "", cus, "Nrm")
    MEL.connect_material_expressions(cell, "", cus, "Cell")
    MEL.connect_material_expressions(width, "", cus, "Width")
    MEL.connect_material_property(cus, "", unreal.MaterialProperty.MP_OPACITY_MASK)

    col = MEL.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -500, -150)
    col.set_editor_property("constant", unreal.LinearColor(0.92, 0.92, 0.92, 1))
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -500, -40)
    rough.set_editor_property("r", 0.8)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m)
    eal.save_loaded_asset(m)
    lines.append("made %s (masked=%s two_sided=%s)" % (path, m.get_editor_property("blend_mode"), m.get_editor_property("two_sided")))


try:
    main()
except Exception:  # noqa: BLE001
    lines.append(traceback.format_exc())
finally:
    with open(LOG, "w") as f:
        f.write("\n".join(lines) + "\n")
