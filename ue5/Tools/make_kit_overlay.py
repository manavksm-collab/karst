"""Editor Python: makes M_KitOverlay, the translucent overlay that dresses the MetaHuman footballers.
Everything is placed by pre-skinned (bind pose) position, in cm, scaled to each body's height.
Mode 0 (body): boots, socks with two stripes, keeper gloves, and kit colour on skin the kit covers.
Mode 1 (outfit): the shirt pattern (1 stripes, 2 hoops, 3 halves, 4 sash), collar rib and sleeve cuffs, side
piping, crest and kit-maker mark, chest sponsor, name and number on the back, sleeve patches, and the shorts'
side stripes and number. Needs the kit textures in /Game/Footie/Kits (Tools/import_kit_textures.py)."""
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
// ---- outfit: shirt and shorts ----
float ax = abs(p.x);
bool front = p.y > 3.0, back = p.y < -3.0;
float club = max(Club, 0.0), slot = max(NameSlot, 0.0);
float n = round(Number), tens = floor(n / 10.0), ones = n - tens * 10.0;
bool two = tens > 0.5;
// texture lookups first (continuous coordinates, so mip selection stays smooth), then the layout logic
float2 cu = float2((p.x - 9.5) / 7.0 + 0.5, (140.0 - p.z) / 7.0 + 0.5);            // crest, left chest
float4 crest = Texture2DSample(Crests, CrestsSampler, (float2(fmod(club, 4.0), floor(club / 4.0)) + saturate(cu)) / float2(4.0, 2.0));
float2 su = float2(p.x / 25.0 + 0.5, (132.75 - p.z) / 12.5);                       // sponsor across the chest
float spon = Texture2DSample(Sponsors, SponsorsSampler, (float2(fmod(club, 2.0), floor(club / 2.0)) + saturate(su)) / float2(2.0, 4.0)).r;
float2 nu = float2(0.5 - p.x / 85.0, (149.15 - p.z) / 5.3);                         // surname across the shoulders
float2 name = Texture2DSample(Names, NamesSampler, (float2(fmod(slot, 2.0), floor(slot / 2.0)) + saturate(nu)) / float2(2.0, 32.0)).rg;
float W = 10.5, H = 21.0;                                                           // back number, read from behind
float xv = -p.x + (two ? W : W * 0.5), nv = (141.0 - p.z) / H;
float2 bT = Texture2DSample(Digits, DigitsSampler, float2((tens + saturate(xv / W)) / 16.0, saturate(nv))).rg;
float2 bO = Texture2DSample(Digits, DigitsSampler, float2((ones + saturate((two ? xv - W : xv) / W)) / 16.0, saturate(nv))).rg;
float Ws = 3.5, Hs = 7.0;                                                           // shorts number, left leg front
float xs = (p.x - 11.0) + (two ? Ws : Ws * 0.5), sv = (86.5 - p.z) / Hs;
float sT = Texture2DSample(Digits, DigitsSampler, float2((tens + saturate(xs / Ws)) / 16.0, saturate(sv))).r;
float sO = Texture2DSample(Digits, DigitsSampler, float2((ones + saturate((two ? xs - Ws : xs) / Ws)) / 16.0, saturate(sv))).r;

float4 c = float4(0, 0, 0, 0);
float4 d;
if (p.z < 94.0)
{
    // shorts: a stripe down each side and the number on the left leg
    if (ax > 14.0 && abs(p.y - 1.5) < 1.1 && p.z > 72.0) c = float4(ShortsTrim, 1);
    if (n > 0.5 && front && xs >= 0.0 && xs <= (two ? 2.0 * Ws : Ws) && sv >= 0.0 && sv <= 1.0)
    {
        float k = two ? (xs < Ws ? sT : sO) : sO;
        d = float4(ShortsPrint, smoothstep(0.3, 0.7, k));
        c = float4((d.rgb * d.a + c.rgb * c.a * (1.0 - d.a)) / max(d.a + c.a * (1.0 - d.a), 1e-4), d.a + c.a * (1.0 - d.a));
    }
    return c;
}
// shirt pattern
if (p.z >= 102.0 && ax <= 30.0)
{
    float m = 0.0;
    if (Pattern > 0.5 && Pattern < 1.5) m = step(0.5, frac((p.x + 100.0) / 9.0));
    else if (Pattern > 1.5 && Pattern < 2.5) m = step(0.5, frac(p.z / 8.0));
    else if (Pattern > 2.5 && Pattern < 3.5) m = p.x > 0.0 ? 1.0 : 0.0;
    else if (Pattern > 3.5) m = abs(p.x + (p.z - 128.0) * 0.75) < 6.5 ? 1.0 : 0.0;
    c = float4(PatternColor, m);
}
// side piping down plain shirts, from the hem to the armpit
if (Pattern < 0.5 && ax > 14.0 && abs(p.y - 2.0) < 0.9 && p.z > 100.0 && p.z < 128.0) c = float4(TrimColor, 1);
// ribbed collar: a band round the neck opening (rim measured on the garment: z 156 front .. 160 back)
float th = atan2(p.x, p.y + 0.25);
float rimZ = 159.0 - 1.9 * cos(th) - 1.3 * cos(2.0 * th);
float rimR = 7.6 - 0.25 * cos(th) - 0.75 * cos(2.0 * th);
float cd = max(length(float2(p.x, p.y + 0.25)) - rimR, 0.0) + max(rimZ - p.z, 0.0);
if (p.z > 148.0 && cd < 2.2) c = float4(TrimColor, 1);
// sleeves: t runs down the upper arm from the shoulder joint, perp is the distance off its axis (outward +)
float sa = ax - 17.9, sh = p.z - 148.6;
float t = sa * 0.608 - sh * 0.794, perp = sa * 0.794 + sh * 0.608;
if (ax > 22.0 && t > 18.0 && abs(perp) < 9.0) c = float4(TrimColor, 1);                 // cuffs
float pr = length(float2(t - 10.5, p.y + 1.5));                                           // league patch
if (ax > 22.0 && perp > 2.0 && pr < 2.6)
    c = float4(pr > 2.05 ? float3(0.03, 0.05, 0.14) : (pr < 0.85 ? float3(0.75, 0.55, 0.18) : float3(0.85, 0.85, 0.85)), 1);
if (front)
{
    if (Club > -0.5 && all(cu >= 0.0) && all(cu <= 1.0))
    {
        d = crest;
        c = float4((d.rgb * d.a + c.rgb * c.a * (1.0 - d.a)) / max(d.a + c.a * (1.0 - d.a), 1e-4), d.a + c.a * (1.0 - d.a));
    }
    // kit-maker mark on the right chest: two slanted bars
    float2 q = float2(p.x + 9.5, p.z - 141.5);
    float2 q1 = q - float2(-0.7, 0.0), q2 = q - float2(0.7, 0.0);
    bool bar = (abs(dot(q1, float2(0.8, -0.6))) < 0.36 && abs(dot(q1, float2(0.6, 0.8))) < 1.4)
            || (abs(dot(q2, float2(0.8, -0.6))) < 0.36 && abs(dot(q2, float2(0.6, 0.8))) < 1.4);
    if (bar) c = float4(TrimColor, 1);
    if (Club > -0.5 && all(su >= 0.0) && all(su <= 1.0))
    {
        d = float4(PrintColor, smoothstep(0.3, 0.7, spon));
        c = float4((d.rgb * d.a + c.rgb * c.a * (1.0 - d.a)) / max(d.a + c.a * (1.0 - d.a), 1e-4), d.a + c.a * (1.0 - d.a));
    }
}
if (back)
{
    if (NameSlot > -0.5 && all(nu >= 0.0) && all(nu <= 1.0))
    {
        d = float4(PrintOutline, smoothstep(0.3, 0.7, name.g));
        c = float4((d.rgb * d.a + c.rgb * c.a * (1.0 - d.a)) / max(d.a + c.a * (1.0 - d.a), 1e-4), d.a + c.a * (1.0 - d.a));
        d = float4(PrintColor, smoothstep(0.3, 0.7, name.r));
        c = float4((d.rgb * d.a + c.rgb * c.a * (1.0 - d.a)) / max(d.a + c.a * (1.0 - d.a), 1e-4), d.a + c.a * (1.0 - d.a));
    }
    if (n > 0.5 && xv >= 0.0 && xv <= (two ? 2.0 * W : W) && nv >= 0.0 && nv <= 1.0)
    {
        float2 k = two ? (xv < W ? bT : bO) : bO;
        d = float4(PrintOutline, smoothstep(0.3, 0.7, k.g));
        c = float4((d.rgb * d.a + c.rgb * c.a * (1.0 - d.a)) / max(d.a + c.a * (1.0 - d.a), 1e-4), d.a + c.a * (1.0 - d.a));
        d = float4(PrintColor, smoothstep(0.3, 0.7, k.r));
        c = float4((d.rgb * d.a + c.rgb * c.a * (1.0 - d.a)) / max(d.a + c.a * (1.0 - d.a), 1e-4), d.a + c.a * (1.0 - d.a));
    }
}
return c;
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
    names = ["P", "Mode", "Gloves", "Pattern", "Scale", "Number", "NameSlot", "Club",
             "GloveColor", "BootColor", "SockColor", "SockStripe", "PatternColor", "ShirtColor", "ShortsColor",
             "TrimColor", "PrintColor", "PrintOutline", "ShortsPrint", "ShortsTrim",
             "Digits", "Names", "Sponsors", "Crests"]
    ins = []
    for n in names:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", n); ins.append(ci)
    cus.set_editor_property("inputs", ins)
    vi = MEL.create_material_expression(m, unreal.MaterialExpressionVertexInterpolator, -900, 0)
    MEL.connect_material_expressions(pos, "", vi, "")
    MEL.connect_material_expressions(vi, "", cus, "P")
    y = 120
    defaults = {"Mode": 0.0, "Gloves": 0.0, "Pattern": 0.0, "Scale": 1.0, "Number": 0.0, "NameSlot": -1.0, "Club": -1.0}
    for n, v in defaults.items():
        e = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -1000, y); y += 90
        e.set_editor_property("parameter_name", n); e.set_editor_property("default_value", v)
        MEL.connect_material_expressions(e, "", cus, n)
    cols = {"GloveColor": (0.9, 0.9, 0.9), "BootColor": (0.02, 0.02, 0.02), "SockColor": (0.9, 0.9, 0.9), "SockStripe": (0.5, 0.0, 0.0), "PatternColor": (1, 1, 1), "ShirtColor": (0.8, 0.8, 0.8), "ShortsColor": (0.9, 0.9, 0.9),
            "TrimColor": (0.9, 0.9, 0.9), "PrintColor": (0.9, 0.9, 0.9), "PrintOutline": (0.02, 0.02, 0.02), "ShortsPrint": (0.02, 0.02, 0.02), "ShortsTrim": (0.02, 0.02, 0.02)}
    for n, c in cols.items():
        e = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -1000, y); y += 120
        e.set_editor_property("parameter_name", n); e.set_editor_property("default_value", unreal.LinearColor(c[0], c[1], c[2], 1))
        mask = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -800, y - 120)
        mask.set_editor_property("r", True); mask.set_editor_property("g", True); mask.set_editor_property("b", True); mask.set_editor_property("a", False)
        MEL.connect_material_expressions(e, "", mask, "")
        MEL.connect_material_expressions(mask, "", cus, n)
    texs = {"Digits": ("T_KitDigits", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS), "Names": ("T_KitNames", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS),
            "Sponsors": ("T_KitSponsors", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS), "Crests": ("T_KitCrests", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)}
    for n, (tn, st) in texs.items():
        tex = unreal.load_asset("/Game/Footie/Kits/" + tn)
        if not tex:
            raise RuntimeError("missing /Game/Footie/Kits/%s: run import_kit_textures.py first" % tn)
        e = MEL.create_material_expression(m, unreal.MaterialExpressionTextureObject, -1000, y); y += 120
        e.set_editor_property("texture", tex); e.set_editor_property("sampler_type", st)
        MEL.connect_material_expressions(e, "", cus, n)
    rgb = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -250, -60)
    for k, v in (("r", True), ("g", True), ("b", True), ("a", False)): rgb.set_editor_property(k, v)
    a = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -250, 60)
    for k, v in (("r", False), ("g", False), ("b", False), ("a", True)): a.set_editor_property(k, v)
    MEL.connect_material_expressions(cus, "", rgb, ""); MEL.connect_material_expressions(cus, "", a, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(a, "", unreal.MaterialProperty.MP_OPACITY)
    r = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -250, 180); r.set_editor_property("r", 0.75)
    # lift the overlay 1.5 mm off the surface it repeats, so it never depth-fights the shirt or skin under it
    nrm = MEL.create_material_expression(m, unreal.MaterialExpressionVertexNormalWS, -500, 320)
    lift = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -250, 320)
    lift.set_editor_property("const_b", 0.15)
    MEL.connect_material_expressions(nrm, "", lift, "A")
    MEL.connect_material_property(lift, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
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
