"""Editor Python: materials and the seat for the stadium that AFootieStadium builds at runtime.
/Game/Footie/Stadium: M_Stad_Concrete, _Facade, _Soffit, _Roof, _Glass (lit boxes), _LED (scrolling ribbon, flashes on goals),
_Light (roof light strips), _Dark, _Seat (colour per instance) and SM_Seat (tip-up plastic seat, faces +X).
UVs on the stadium are in metres: U round the bowl, V up the profile. Log: make_stadium_assets.log next to this script."""
import os
import traceback

import unreal

MEL = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
OUT = "/Game/Footie/Stadium"
D = os.path.dirname(os.path.abspath(__file__))
log = []

HASH = """
struct FN {
  float h(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
  float n2(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    return lerp(lerp(h(i), h(i + float2(1, 0)), f.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), f.x), f.y); }
};
FN fn;
"""

# Custom node bodies: inputs UV (metres), WP (world, metres), T (time) and the named parameters; float4 = rgb + roughness
CODE = {
    "M_Stad_Concrete": """
float n = fn.n2(WP.xy * 0.7) * 0.6 + fn.n2(WP.xy * 4.1 + WP.z) * 0.4;
float edge = smoothstep(0.0, 0.04, frac(UV.y / 0.8)) ;
float3 c = float3(0.36, 0.36, 0.37) * (0.86 + 0.18 * n) * (0.9 + 0.1 * edge);
return float4(c, 0.85);""",
    "M_Stad_Facade": """
float px = frac(UV.x / 1.6), py = frac(UV.y / 3.2);
float seam = (px < 0.02 || py < 0.015) ? 0.55 : 1.0;
float band = (UV.y > 9.0 && UV.y < 10.4) ? 1.0 : 0.0;
float3 c = lerp(float3(0.58, 0.6, 0.63), Accent, band) * seam * (0.94 + 0.06 * fn.n2(UV * 0.3));
return float4(c, 0.45);""",
    "M_Stad_Soffit": """
float beam = frac(UV.x / 6.0) < 0.06 ? 0.6 : 1.0;
return float4(float3(0.09, 0.09, 0.1) * beam, 0.8);""",
    "M_Stad_Roof": """
float rib = 0.85 + 0.15 * step(0.5, frac(UV.x / 0.45));
return float4(float3(0.5, 0.52, 0.55) * rib, 0.4);""",
    "M_Stad_Glass": """
float m = frac(UV.x / 2.4); float r = frac(UV.y / 2.2);
float frame = (m < 0.05 || r < 0.06) ? 1.0 : 0.0;
float lit = step(0.35, fn.h(floor(float2(UV.x / 2.4, UV.y / 2.2)) + 3.1));
float3 c = frame > 0.5 ? float3(0.12, 0.12, 0.13) : float3(0.03, 0.04, 0.05);
return float4(c, frame > 0.5 ? 0.5 : 0.05);""",
}
GLASS_EMIT = """
float m = frac(UV.x / 2.4); float r = frac(UV.y / 2.2);
float frame = (m < 0.05 || r < 0.06) ? 1.0 : 0.0;
float lit = step(0.35, fn.h(floor(float2(UV.x / 2.4, UV.y / 2.2)) + 3.1));
return (1 - frame) * lit * float3(1.0, 0.78, 0.5) * 1.6;"""
LED = """
// a dot-matrix ribbon: two team colours chasing round the ground, then the scorer's colour pulsing after a goal
float u = UV.x; float v = UV.y;
float dots = smoothstep(0.5, 0.2, length(frac(float2(u * 6.0, v * 5.0)) - 0.5));
float chase = frac((u - T * 9.0) / 14.0);
float3 c = chase < 0.5 ? ColorA : ColorB;
float arrow = step(abs(frac((u - T * 9.0) / 3.5 + abs(v - 0.5) * 0.6) - 0.5), 0.18);
c = lerp(c, float3(1, 1, 1), arrow * 0.2);
float pulse = 0.5 + 0.5 * sin(T * 12.0);
c = lerp(c, FlashColor * (0.6 + 0.8 * pulse), Flash);
return c * (0.35 + 0.65 * dots) * 1.6;"""


def fresh(path, cls, factory):
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    d, n = path.rsplit("/", 1)
    return AT.create_asset(n, d, cls, factory)


def custom(m, code, outtype, inputs, x=-500, y=0):
    cu = MEL.create_material_expression(m, unreal.MaterialExpressionCustom, x, y)
    cu.set_editor_property("code", HASH + "\n" + code if "h(" in code or "n2(" in code else code)
    cu.set_editor_property("output_type", outtype)
    ins = []
    for n in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    cu.set_editor_property("inputs", ins)
    return cu


def wire_common(m, cu, names):
    """UV, WP (metres) and T into a custom node."""
    if "UV" in names:
        uv = MEL.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -900, 0)
        MEL.connect_material_expressions(uv, "", cu, "UV")
    if "WP" in names:
        wp = MEL.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1000, 100)
        k = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -800, 100)
        k.set_editor_property("const_b", 0.01)
        MEL.connect_material_expressions(wp, "", k, "A")
        MEL.connect_material_expressions(k, "", cu, "WP")
    if "T" in names:
        t = MEL.create_material_expression(m, unreal.MaterialExpressionTime, -900, 200)
        MEL.connect_material_expressions(t, "", cu, "T")


def rgb_a(m, cu):
    rgb = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -250, -60)
    for ch, v in (("r", True), ("g", True), ("b", True), ("a", False)):
        rgb.set_editor_property(ch, v)
    al = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -250, 60)
    for ch, v in (("r", False), ("g", False), ("b", False), ("a", True)):
        al.set_editor_property(ch, v)
    MEL.connect_material_expressions(cu, "", rgb, "")
    MEL.connect_material_expressions(cu, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_ROUGHNESS)


def vec_param(m, cu, name, val, y):
    e = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -1100, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", unreal.LinearColor(*val, 1))
    k = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -900, y)
    for ch, v in (("r", True), ("g", True), ("b", True), ("a", False)):
        k.set_editor_property(ch, v)
    MEL.connect_material_expressions(e, "", k, "")
    MEL.connect_material_expressions(k, "", cu, name)


def surface(name, code, metallic=0.0, extra=None):
    m = fresh("%s/%s" % (OUT, name), unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("two_sided", True)
    names = ["UV", "WP"] + ([n for n, _ in extra] if extra else [])
    cu = custom(m, code, unreal.CustomMaterialOutputType.CMOT_FLOAT4, names)
    wire_common(m, cu, names)
    for i, (n, v) in enumerate(extra or []):
        vec_param(m, cu, n, v, 300 + i * 120)
    rgb_a(m, cu)
    if metallic:
        k = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -250, 200)
        k.set_editor_property("r", metallic)
        MEL.connect_material_property(k, "", unreal.MaterialProperty.MP_METALLIC)
    return m


def finish(m):
    MEL.recompile_material(m)
    eal.save_loaded_asset(m)
    log.append("material " + m.get_path_name())


def make_materials():
    finish(surface("M_Stad_Concrete", CODE["M_Stad_Concrete"]))
    finish(surface("M_Stad_Facade", CODE["M_Stad_Facade"], 0.35, [("Accent", (0.05, 0.12, 0.35))]))
    finish(surface("M_Stad_Soffit", CODE["M_Stad_Soffit"]))
    finish(surface("M_Stad_Roof", CODE["M_Stad_Roof"], 0.7))
    g = surface("M_Stad_Glass", CODE["M_Stad_Glass"], 0.2)
    ce = custom(g, GLASS_EMIT, unreal.CustomMaterialOutputType.CMOT_FLOAT3, ["UV"], -500, 300)
    wire_common(g, ce, ["UV"])
    MEL.connect_material_property(ce, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(g)
    # LED ribbon: unlit
    led = fresh(OUT + "/M_Stad_LED", unreal.Material, unreal.MaterialFactoryNew())
    led.set_editor_property("two_sided", True)
    led.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    names = ["UV", "T", "ColorA", "ColorB", "FlashColor", "Flash"]
    cu = custom(led, LED, unreal.CustomMaterialOutputType.CMOT_FLOAT3, names)
    wire_common(led, cu, names)
    vec_param(led, cu, "ColorA", (0.8, 0.05, 0.05), 300)
    vec_param(led, cu, "ColorB", (0.9, 0.9, 0.9), 420)
    vec_param(led, cu, "FlashColor", (1, 0.8, 0.1), 540)
    fl = MEL.create_material_expression(led, unreal.MaterialExpressionScalarParameter, -1100, 660)
    fl.set_editor_property("parameter_name", "Flash")
    fl.set_editor_property("default_value", 0.0)
    MEL.connect_material_expressions(fl, "", cu, "Flash")
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(led)
    for name, col, emit in (("M_Stad_Light", (1.0, 0.98, 0.92), 40.0), ("M_Stad_Dark", (0.004, 0.004, 0.005), 0.0)):
        m = fresh("%s/%s" % (OUT, name), unreal.Material, unreal.MaterialFactoryNew())
        m.set_editor_property("two_sided", True)
        c = MEL.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, 0)
        c.set_editor_property("constant", unreal.LinearColor(*col, 1))
        MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
        if emit:
            k = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -250, 100)
            k.set_editor_property("const_b", emit)
            MEL.connect_material_expressions(c, "", k, "A")
            MEL.connect_material_property(k, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        finish(m)
    # seats: colour per instance
    s = fresh(OUT + "/M_Stad_Seat", unreal.Material, unreal.MaterialFactoryNew())
    e = MEL.create_material_expression(s, unreal.MaterialExpressionPerInstanceCustomData3Vector, -400, 0)
    e.set_editor_property("data_index", 0)
    MEL.connect_material_property(e, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = MEL.create_material_expression(s, unreal.MaterialExpressionConstant, -400, 200)
    r.set_editor_property("r", 0.35)
    MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    s.set_editor_property("used_with_instanced_static_meshes", True)
    finish(s)


def make_seat():
    PR = unreal.GeometryScript_Primitives
    dm = unreal.DynamicMesh()
    po = unreal.GeometryScriptPrimitiveOptions()

    def box(cx, cy, cz, sx, sy, sz, pitch=0.0):
        t = unreal.Transform(unreal.Vector(cx, cy, cz), unreal.Rotator(0, pitch, 0), unreal.Vector(1, 1, 1))
        PR.append_box(dm, po, t, sx, sy, sz, 0, 0, 0, unreal.GeometryScriptPrimitiveOriginMode.CENTER)
    box(0, 0, 21, 6, 6, 42)            # pedestal
    box(2, 0, 44, 40, 46, 5)           # seat pan
    box(-19, 0, 66, 4, 46, 40, -12)    # back, leaning back a little
    unreal.GeometryScript_Normals.recompute_normals(dm, unreal.GeometryScriptCalculateNormalsOptions())
    path = OUT + "/SM_Seat"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    o = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
    o.enable_recompute_normals = False
    o.enable_collision = False
    r = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dm, path, o)
    sm = r[0] if isinstance(r, tuple) else r
    if sm:
        sm.set_material(0, unreal.load_asset(OUT + "/M_Stad_Seat"))
        eal.save_loaded_asset(sm)
    log.append("seat %s" % (sm.get_path_name() if sm else r))


try:
    make_materials()
    make_seat()
    log.append("ALL DONE")
except Exception:  # noqa: BLE001
    log.append(traceback.format_exc())
open(os.path.join(D, "make_stadium_assets.log"), "w").write("\n".join(log) + "\n")
