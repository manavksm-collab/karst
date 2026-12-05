"""Editor Python: the living pitch and the stadium big screen.
Makes, in /Game/Footie/Stadium:
  RT_PitchWear   wear map the game paints into (R trampled grass, G soil scuffs, B dew knocked off)
  RT_BigScreen   what the big screens show (the game draws the feed, scores and goal takeovers into it)
  M_Pitch        turf: mowing stripes that change with the viewing angle, wind sheen, patchy colour, blade grain,
                 painted lines, a worn goalmouth, and the wear map on top
  M_PitchShell   one layer of grass blades (shell texturing); the game stacks a few under close cameras
  M_GrassBit     grass chips and soil clods kicked up by kicks, slides and bounces (per-instance colour)
  M_BigScreen    LED face: the screen render target through a pixel grid
  M_ScreenFrame, M_ScreenSteel, and SM_BigScreen imported from ue5/Blender/SM_BigScreen.fbx (make_bigscreen.py)
Run after the FootieGame plugin is built. Log: make_pitch_assets.log next to this script."""
import os, traceback, unreal
MEL = unreal.MaterialEditingLibrary; eal = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools()
D = os.path.dirname(os.path.abspath(__file__)); out = []
DIR = "/Game/Footie/Stadium"

PRELUDE = r"""
struct FGrass
{
    float h(float2 p) { p = frac(p * float2(123.34, 456.21)); p += dot(p, p + 45.32); return frac(p.x * p.y); }
    float vn(float2 p)
    {
        float2 i = floor(p), f = frac(p), u = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(h(i), h(i + float2(1, 0)), u.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), u.x), u.y);
    }
    float fbm(float2 p) { return 0.5 * vn(p) + 0.3 * vn(p * 2.03 + 7.1) + 0.2 * vn(p * 4.01 + 3.7); }
    float seg(float2 p, float2 a, float2 b) { float2 pa = p - a, ba = b - a; return length(pa - ba * saturate(dot(pa, ba) / dot(ba, ba))); }
    // distance (m) to the nearest painted line; the pitch is symmetric, so work in |x|, |y|
    float lines(float2 q, float L, float W)
    {
        float2 a = abs(q); float d = 1e3;
        d = min(d, seg(a, float2(0, W), float2(L, W)));            // touchline
        d = min(d, seg(a, float2(L, 0), float2(L, W)));            // goal line
        d = min(d, a.x);                                           // halfway line
        d = min(d, abs(length(q) - 9.15));                         // centre circle
        d = min(d, max(length(q) - 0.1, 0.0));                     // centre spot
        d = min(d, seg(a, float2(L, 20.16), float2(L - 16.5, 20.16)));
        d = min(d, seg(a, float2(L - 16.5, 0), float2(L - 16.5, 20.16)));
        d = min(d, seg(a, float2(L, 9.16), float2(L - 5.5, 9.16)));
        d = min(d, seg(a, float2(L - 5.5, 0), float2(L - 5.5, 9.16)));
        float2 ps = float2(L - 11.0, 0);
        d = min(d, max(length(a - ps) - 0.1, 0.0));                // penalty spot
        if (a.x < L - 16.5) d = min(d, abs(length(a - ps) - 9.15)); // the D
        if (a.x <= L && a.y <= W) d = min(d, abs(length(a - float2(L, W)) - 1.0)); // corner arcs
        if (a.y > W + 0.2 || a.x > L + 0.2) d = max(d, 0.5);      // nothing outside the field
        return d;
    }
};
FGrass g;
// pitch frame: metres from the centre spot, x goal to goal, y across
float2 q = float2(dot(Rel.xy, Axis.xy), dot(Rel.xy, float2(-Axis.y, Axis.x))) * 0.01;
float2 vp = float2(dot(V.xy, Axis.xy), dot(V.xy, float2(-Axis.y, Axis.x)));
float2 Ext = float2(HalfL + 8.0, HalfW + 7.0);
float4 wr = Texture2DSample(Wear, WearSampler, q / (2.0 * Ext) + 0.5);
float tr = saturate(wr.r), sc = saturate(wr.g), dw = saturate(wr.b);
float fp = max(max(abs(ddx(q.x)), abs(ddy(q.x))), max(abs(ddx(q.y)), abs(ddy(q.y))));
float aa = saturate(1.0 - fp * 60.0);
"""

COLOR = r"""
// mowing stripes: alternate stripes lie the other way, so they read light or dark depending on where you stand
float si = floor((q.x + HalfL) / 5.25);
float sg = (fmod(si + 1000.0, 2.0) < 1.0) ? 1.0 : -1.0;
float graze = saturate(1.0 - abs(V.z));
float wind = g.vn(q * 0.06 + Time * float2(0.05, 0.035));
float sheen = sg * (0.3 + 0.7 * abs(vp.y) * (0.55 + 0.45 * graze)) * sign(vp.y + 1e-4) * (1.0 - 0.55 * tr) + (wind - 0.5) * 0.3;
float3 col = lerp(GrassA, GrassB, saturate(0.5 + 0.5 * sheen));
col *= lerp(0.86, 1.12, g.fbm(q * 0.09));
float dry = smoothstep(0.62, 0.85, g.fbm(q * 0.035 + 11.0));
col = lerp(col, col * float3(1.35, 1.1, 0.55), dry * 0.35);
float gr = g.h(floor(q * 90.0)) - 0.5;
col *= 1.0 + gr * 0.22 * aa;
float2 aq = abs(q);
float worn = exp(-pow((HalfL - aq.x) / 3.5, 2.0)) * smoothstep(10.0, 3.0, aq.y) * step(aq.x, HalfL + 1.0);
worn = max(worn, 0.6 * exp(-dot(aq - float2(HalfL - 11.0, 0), aq - float2(HalfL - 11.0, 0)) / 1.5));
col = lerp(col, float3(0.13, 0.12, 0.05), worn * 0.35);
col *= 1.0 + tr * 0.2; col = lerp(col, col * float3(1.15, 1.05, 0.7), tr * 0.4);
col *= 1.0 - dw * 0.25;
float sn = g.vn(q * 9.0);
float soil = smoothstep(0.15, 0.7, sc * (0.55 + 0.9 * sn) + worn * 0.25 * sn);
float3 soilC = float3(0.075, 0.05, 0.03) * (0.8 + 0.4 * g.vn(q * 30.0));
col = lerp(col, soilC, soil);
float ld = g.lines(q, HalfL, HalfW);
float lw = 0.06 + 0.006 * (g.vn(q * 40.0) - 0.5);
float laa = max(fp * 1.5, 0.004);
float paint = (1.0 - smoothstep(lw - laa, lw + laa, ld)) * (1.0 - 0.7 * soil);
col = lerp(col, float3(0.72, 0.74, 0.7) * (0.92 + gr * 0.15 * aa), paint);
col = lerp(col, dot(col, float3(0.3, 0.59, 0.11)).xxx, 0.12) * 0.86;   // a touch less lime under a bright sky
float rough = lerp(lerp(0.9, 0.8, tr), 0.95, soil) - dw * 0.1;
if (Mode > 0.5)
{
    // one shell of blades: a blade per ~4 mm cell, tapering to its tip; trampled or scuffed grass is shorter
    float2 sway = float2(0.7, 0.4) * Layer * Layer * 0.004 * sin(Time * 2.3 + g.vn(q * 0.5) * 6.28);
    float2 bq = (q + sway) * 260.0, ci = floor(bq), cf = frac(bq) - 0.5;
    float r1 = g.h(ci), r2 = g.h(ci + 17.3), r3 = g.h(ci + 5.1);
    float bh = (0.45 + 0.55 * r1) * (1.0 - 0.8 * tr) * (1.0 - soil) * (1.0 - 0.6 * paint);
    float rad = 0.42 * (1.0 - Layer / max(bh, 1e-3));
    float fade = saturate((FadeEnd - Depth * 0.01) / max(FadeEnd - FadeStart, 0.01));
    float m = (Layer < bh && length(cf - (float2(r2, r3) - 0.5) * 0.4) < rad && r3 < fade) ? 1.0 : 0.0;
    return float4(col * lerp(0.5, 1.15, Layer) * lerp(float3(1, 1, 1), float3(1.1, 1.08, 0.8), Layer * 0.4), m);
}
return float4(col, rough);
"""

NORMAL = r"""
// blade grain and soil lumps as a bump, faded out where it would only shimmer
float2 e = float2(0.004, 0);
float sn = g.vn(q * 9.0);
#define HGT(p) (0.6 * g.vn((p) * 35.0) + 0.4 * g.vn((p) * 90.0) + sc * 1.5 * g.vn((p) * 12.0))
float h0 = HGT(q), hx = HGT(q + e.xy), hy = HGT(q + e.yx);
float k = 0.0025 / 0.004 * aa;
float3 n = normalize(float3(-(hx - h0) * k, -(hy - h0) * k, 1.0));
return float3(n.x * Axis.x - n.y * Axis.y, n.x * Axis.y + n.y * Axis.x, n.z);
"""

SCREEN = r"""
// LED wall: the picture through a grid of square diodes, a touch of glow between them
float2 uv = float2(1.0 - UV.x, UV.y);   // the face is mirrored by the Blender -> Unreal axis flip
float2 px = uv * float2(320.0, 180.0);
float2 f = abs(frac(px) - 0.5);
float dmask = smoothstep(0.48, 0.32, max(f.x, f.y));
float3 c = Texture2DSample(Screen, ScreenSampler, uv).rgb;
return c * Brightness * (0.35 + 0.75 * dmask);
"""


def fresh(name, cls=unreal.Material, factory=None):
    path = "%s/%s" % (DIR, name)
    if eal.does_asset_exist(path): eal.delete_asset(path)
    return AT.create_asset(name, DIR, cls, factory or unreal.MaterialFactoryNew())


def custom(m, code, otype, names, x, y):
    c = MEL.create_material_expression(m, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code); c.set_editor_property("output_type", otype)
    ins = []
    for n in names:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", n); ins.append(ci)
    c.set_editor_property("inputs", ins)
    return c


def scalar(m, name, v, x, y):
    e = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name); e.set_editor_property("default_value", v); return e


def vector3(m, name, c, x, y):
    e = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name); e.set_editor_property("default_value", unreal.LinearColor(c[0], c[1], c[2], 1))
    k = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, x + 200, y)
    for ch, v in (("r", True), ("g", True), ("b", True), ("a", False)): k.set_editor_property(ch, v)
    MEL.connect_material_expressions(e, "", k, ""); return k


def make_rt(name, w, h):
    path = "%s/%s" % (DIR, name)
    rt = unreal.load_asset(path) if eal.does_asset_exist(path) else AT.create_asset(name, DIR, unreal.TextureRenderTarget2D, unreal.TextureRenderTargetFactoryNew())
    rt.set_editor_property("size_x", w); rt.set_editor_property("size_y", h)
    rt.set_editor_property("render_target_format", unreal.TextureRenderTargetFormat.RTF_RGBA16F)
    rt.set_editor_property("clear_color", unreal.LinearColor(0, 0, 0, 1))
    rt.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP); rt.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    eal.save_loaded_asset(rt); return rt


def pitch_material(name, shell):
    m = fresh(name)
    if shell:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property("opacity_mask_clip_value", 0.5)
    else:
        m.set_editor_property("tangent_space_normal", False)
    wp = MEL.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1600, -200)
    org = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -1600, -80)
    org.set_editor_property("parameter_name", "Origin"); org.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 0))
    org3 = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -1400, -80)
    for ch, v in (("r", True), ("g", True), ("b", True), ("a", False)): org3.set_editor_property(ch, v)
    MEL.connect_material_expressions(org, "", org3, "")
    rel = MEL.create_material_expression(m, unreal.MaterialExpressionSubtract, -1200, -160)
    MEL.connect_material_expressions(wp, "", rel, "A"); MEL.connect_material_expressions(org3, "", rel, "B")
    cv = MEL.create_material_expression(m, unreal.MaterialExpressionCameraVectorWS, -1600, 40)
    tm = MEL.create_material_expression(m, unreal.MaterialExpressionTime, -1600, 120)
    dep = MEL.create_material_expression(m, unreal.MaterialExpressionPixelDepth, -1600, 200)
    axis = vector3(m, "Axis", (1, 0, 0), -1600, 280)
    hl = scalar(m, "HalfL", 52.5, -1600, 380); hw = scalar(m, "HalfW", 34.0, -1600, 460)
    ga = vector3(m, "GrassA", (0.045, 0.17, 0.035), -1600, 540); gb = vector3(m, "GrassB", (0.06, 0.21, 0.045), -1600, 640)
    wear = MEL.create_material_expression(m, unreal.MaterialExpressionTextureObjectParameter, -1600, 740)
    wear.set_editor_property("parameter_name", "Wear"); wear.set_editor_property("texture", unreal.load_asset(DIR + "/RT_PitchWear"))
    wear.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    mode = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -1600, 860); mode.set_editor_property("r", 1.0 if shell else 0.0)
    common = {"Rel": rel, "V": cv, "Time": tm, "Depth": dep, "Axis": axis, "HalfL": hl, "HalfW": hw, "GrassA": ga, "GrassB": gb, "Wear": wear, "Mode": mode}
    if shell:
        lay = scalar(m, "Layer", 0.0, -1600, 940)  # per shell component: custom primitive data 0
        lay.set_editor_property("use_custom_primitive_data", True); lay.set_editor_property("primitive_data_index", 0)
        common["Layer"] = lay; common["FadeStart"] = scalar(m, "FadeStart", 6.0, -1600, 1020); common["FadeEnd"] = scalar(m, "FadeEnd", 14.0, -1600, 1100)
    else:
        for n, v in (("Layer", 0.0), ("FadeStart", 0.0), ("FadeEnd", 1.0)):
            c = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -1600, 1000); c.set_editor_property("r", v); common[n] = c
    names = list(common.keys())
    col = custom(m, PRELUDE + COLOR, unreal.CustomMaterialOutputType.CMOT_FLOAT4, names, -700, 0)
    for n, e in common.items(): MEL.connect_material_expressions(e, "", col, n)
    rgb = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -400, -60)
    for ch, v in (("r", True), ("g", True), ("b", True), ("a", False)): rgb.set_editor_property(ch, v)
    al = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -400, 60)
    for ch, v in (("r", False), ("g", False), ("b", False), ("a", True)): al.set_editor_property(ch, v)
    MEL.connect_material_expressions(col, "", rgb, ""); MEL.connect_material_expressions(col, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    if shell:
        MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY_MASK)
        r = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 180); r.set_editor_property("r", 0.8)
        MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    else:
        MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_ROUGHNESS)
        nrm = custom(m, PRELUDE + NORMAL, unreal.CustomMaterialOutputType.CMOT_FLOAT3, names, -700, 400)
        for n, e in common.items(): MEL.connect_material_expressions(e, "", nrm, n)
        MEL.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    # grass barely mirrors the sun, and not at all at a glancing angle (where a smooth surface would turn white)
    sp = custom(m, "return 0.12 * saturate(abs(V.z) * 3.0);", unreal.CustomMaterialOutputType.CMOT_FLOAT1, ["V"], -400, 260)
    MEL.connect_material_expressions(cv, "", sp, "V")
    MEL.connect_material_property(sp, "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.recompile_material(m); eal.save_loaded_asset(m)
    return m


def flat_material(name, color, rough, metal, two_sided=False, instanced=False, per_instance=None):
    m = fresh(name)
    if two_sided: m.set_editor_property("two_sided", True)
    if instanced: m.set_editor_property("used_with_instanced_static_meshes", True)
    if per_instance:
        a = MEL.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -600, -100); a.set_editor_property("constant", unreal.LinearColor(*per_instance[0], 1))
        b = MEL.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -600, 0); b.set_editor_property("constant", unreal.LinearColor(*per_instance[1], 1))
        k = MEL.create_material_expression(m, unreal.MaterialExpressionPerInstanceCustomData, -600, 100); k.set_editor_property("data_index", 0)
        lp = MEL.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -300, 0)
        MEL.connect_material_expressions(a, "", lp, "A"); MEL.connect_material_expressions(b, "", lp, "B"); MEL.connect_material_expressions(k, "", lp, "Alpha")
        MEL.connect_material_property(lp, "", unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        c = MEL.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, 0); c.set_editor_property("constant", unreal.LinearColor(*color, 1))
        MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    for prop, v, y in ((unreal.MaterialProperty.MP_ROUGHNESS, rough, 120), (unreal.MaterialProperty.MP_METALLIC, metal, 200)):
        c = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -400, y); c.set_editor_property("r", v)
        MEL.connect_material_property(c, "", prop)
    MEL.recompile_material(m); eal.save_loaded_asset(m)
    return m


def screen_material():
    m = fresh("M_BigScreen")
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    tex = MEL.create_material_expression(m, unreal.MaterialExpressionTextureObjectParameter, -900, 0)
    tex.set_editor_property("parameter_name", "Screen"); tex.set_editor_property("texture", unreal.load_asset(DIR + "/RT_BigScreen"))
    tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    uv = MEL.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -900, 140)
    br = scalar(m, "Brightness", 3.0, -900, 240)
    c = custom(m, SCREEN, unreal.CustomMaterialOutputType.CMOT_FLOAT3, ["UV", "Screen", "Brightness"], -500, 0)
    MEL.connect_material_expressions(uv, "", c, "UV"); MEL.connect_material_expressions(tex, "", c, "Screen"); MEL.connect_material_expressions(br, "", c, "Brightness")
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(m); eal.save_loaded_asset(m)
    return m


def import_screen(mats):
    fbx = os.path.normpath(os.path.join(D, "..", "Blender", "SM_BigScreen.fbx"))
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", fbx); t.set_editor_property("destination_path", DIR)
    t.set_editor_property("destination_name", "SM_BigScreen"); t.set_editor_property("automated", True); t.set_editor_property("replace_existing", True); t.set_editor_property("save", True)
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True); ui.set_editor_property("import_materials", False); ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_as_skeletal", False)
    ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
    ui.static_mesh_import_data.set_editor_property("generate_lightmap_u_vs", False)
    ui.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
    t.set_editor_property("options", ui)
    AT.import_asset_tasks([t])
    sm = unreal.load_asset(DIR + "/SM_BigScreen")
    if not sm: raise RuntimeError("SM_BigScreen import failed from %s" % fbx)
    sms = sm.get_editor_property("static_materials")
    for i, s in enumerate(sms):
        n = str(s.material_slot_name)
        for key, mat in mats.items():
            if key in n: sm.set_material(i, mat)
    eal.save_loaded_asset(sm)
    b = sm.get_bounding_box()
    return "SM_BigScreen slots %s bounds %s .. %s" % ([str(s.material_slot_name) for s in sms], b.min, b.max)


try:
    make_rt("RT_PitchWear", 1024, 704); make_rt("RT_BigScreen", 1024, 576)
    pitch_material("M_Pitch", False); pitch_material("M_PitchShell", True)
    flat_material("M_GrassBit", None, 0.8, 0.0, two_sided=True, instanced=True, per_instance=((0.05, 0.2, 0.03), (0.08, 0.05, 0.03)))
    screen = screen_material()
    frame = flat_material("M_ScreenFrame", (0.02, 0.022, 0.025), 0.45, 0.6)
    steel = flat_material("M_ScreenSteel", (0.35, 0.36, 0.38), 0.4, 0.9)
    out.append(import_screen({"Screen": screen, "Frame": frame, "Steel": steel}))
    out.append("ALL DONE")
except Exception:
    out.append(traceback.format_exc())
open(os.path.join(D, "make_pitch_assets.log"), "w").write("\n".join(str(x) for x in out) + "\n")
