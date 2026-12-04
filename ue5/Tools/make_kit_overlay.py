"""M_KitOverlay: translucent overlay painted by pre-skinned (bind pose) position.
Mode 0 (body): boots below the ankle, socks with two stripes up the shins, optional gloves.
Mode 1 (outfit): the shirt pattern (1 stripes, 2 hoops, 3 halves, 4 sash) above the waist."""
import os, traceback, unreal
MEL = unreal.MaterialEditingLibrary; eal = unreal.EditorAssetLibrary
D = os.path.dirname(os.path.abspath(__file__)); out = []  # log goes next to this script
CODE = r"""
// bind-pose position, normalised to a 169.75 cm head height so every body shares the same regions
float3 p = P / max(Scale, 0.5);
if (Mode < 0.5)
{
    // keeper gloves: the hands hang out to the side, below the wrist (hand_l ~ x 51, z 107)
    if (Gloves > 0.5 && abs(p.x) > 46.0 && p.z > 80.0 && p.z < 112.0) return float4(GloveColor, 1);
    if (p.z < 11.0) return float4(BootColor, 1);
    if (p.z < 47.0)
    {
        float s = ((p.z > 39.0 && p.z < 41.5) || (p.z > 43.0 && p.z < 45.5)) ? 1.0 : 0.0;
        return float4(lerp(SockColor, SockStripe, s), 1);
    }
    // skin that the kit covers takes the kit colour, so a thigh or shoulder poking through the cloth reads as cloth
    if (p.z > 73.0 && p.z < 99.0 && abs(p.x) < 27.0) return float4(ShortsColor, 1);
    if (p.z >= 99.0 && p.z < 147.0 && abs(p.x) < 19.0) return float4(ShirtColor, 1);   // torso
    if (p.z > 132.0 && p.z < 150.0 && abs(p.x) < 30.0) return float4(ShirtColor, 1);   // shoulders, under the sleeves
    return float4(0, 0, 0, 0);
}
if (p.z < 102.0 || abs(p.x) > 30.0) return float4(0, 0, 0, 0);
float m = 0.0;
if (Pattern > 0.5 && Pattern < 1.5) m = step(0.5, frac((p.x + 100.0) / 9.0));
else if (Pattern > 1.5 && Pattern < 2.5) m = step(0.5, frac(p.z / 8.0));
else if (Pattern > 2.5 && Pattern < 3.5) m = p.x > 0.0 ? 1.0 : 0.0;
else if (Pattern > 3.5) m = abs(p.x + (p.z - 128.0) * 0.75) < 6.5 ? 1.0 : 0.0;
return float4(PatternColor, m);
"""
try:
    path = "/Game/Footie/Stadium/M_KitOverlay"
    if eal.does_asset_exist(path): eal.delete_asset(path)
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_KitOverlay", "/Game/Footie/Stadium", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    m.set_editor_property("used_with_skeletal_mesh", True)
    pos = MEL.create_material_expression(m, unreal.MaterialExpressionPreSkinnedPosition, -1200, 0)
    cus = MEL.create_material_expression(m, unreal.MaterialExpressionCustom, -500, 0)
    cus.set_editor_property("code", CODE)
    cus.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    names = ["P", "Mode", "Gloves", "Pattern", "Scale", "GloveColor", "BootColor", "SockColor", "SockStripe", "PatternColor", "ShirtColor", "ShortsColor"]
    ins = []
    for n in names:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", n); ins.append(ci)
    cus.set_editor_property("inputs", ins)
    vi = MEL.create_material_expression(m, unreal.MaterialExpressionVertexInterpolator, -900, 0)
    MEL.connect_material_expressions(pos, "", vi, "")
    MEL.connect_material_expressions(vi, "", cus, "P")
    y = 120
    defaults = {"Mode": 0.0, "Gloves": 0.0, "Pattern": 0.0, "Scale": 1.0}
    for n, v in defaults.items():
        e = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -1000, y); y += 90
        e.set_editor_property("parameter_name", n); e.set_editor_property("default_value", v)
        MEL.connect_material_expressions(e, "", cus, n)
    cols = {"GloveColor": (0.9, 0.9, 0.9), "BootColor": (0.02, 0.02, 0.02), "SockColor": (0.9, 0.9, 0.9), "SockStripe": (0.5, 0.0, 0.0), "PatternColor": (1, 1, 1), "ShirtColor": (0.8, 0.8, 0.8), "ShortsColor": (0.9, 0.9, 0.9)}
    for n, c in cols.items():
        e = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -1000, y); y += 120
        e.set_editor_property("parameter_name", n); e.set_editor_property("default_value", unreal.LinearColor(c[0], c[1], c[2], 1))
        mask = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -800, y - 120)
        mask.set_editor_property("r", True); mask.set_editor_property("g", True); mask.set_editor_property("b", True); mask.set_editor_property("a", False)
        MEL.connect_material_expressions(e, "", mask, "")
        MEL.connect_material_expressions(mask, "", cus, n)
    rgb = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -250, -60)
    for k, v in (("r", True), ("g", True), ("b", True), ("a", False)): rgb.set_editor_property(k, v)
    a = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -250, 60)
    for k, v in (("r", False), ("g", False), ("b", False), ("a", True)): a.set_editor_property(k, v)
    MEL.connect_material_expressions(cus, "", rgb, ""); MEL.connect_material_expressions(cus, "", a, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(a, "", unreal.MaterialProperty.MP_OPACITY)
    r = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -250, 180); r.set_editor_property("r", 0.75)
    MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m); eal.save_loaded_asset(m)
    out.append("made %s" % path)
    try:
        out.append("errors: %s" % unreal.MaterialEditingLibrary.get_material_compile_errors(m) if hasattr(unreal.MaterialEditingLibrary, "get_material_compile_errors") else "n/a")
    except Exception as e:
        out.append("err query %s" % e)
except Exception:
    out.append(traceback.format_exc())
open(os.path.join(D, "make_kit_overlay.log"), "w").write("\n".join(out) + "\n")
