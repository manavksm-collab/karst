"""Editor Python: the match ball and the players' boots.
- Imports ue5/Blender/SM_Ball.fbx (make_ball.py) to /Game/Footie/Ball/SM_Ball with its panel, accent and seam materials,
  and makes M_BallShadow, the soft contact shadow under the ball.
- For every built footballer (/Game/Footie/MetaHumans/Players|Keepers/MHC_*): takes the feet of the body mesh,
  wraps each foot in a closed shoe (its convex hull, remeshed and smoothed: no toes, a flat sole) and transfers the
  foot's skinning onto it, so the boots bend with the foot. Saved as SKM_<name>_Boots next to the character, with M_Boot (upper, laces, side stripe, heel, sole).
Log: make_ball_and_boots.log next to this script."""
import os, traceback, unreal
MEL = unreal.MaterialEditingLibrary; eal = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools()
LS = unreal.GeometryScript_List; GS = unreal.GeometryScript_MeshQueries; AU = unreal.GeometryScript_AssetUtils
D = os.path.dirname(os.path.abspath(__file__)); out = []
BALL = "/Game/Footie/Ball"

BOOT = r"""
// pre-skinned position (cm, bind pose, normalised to a 169.75 cm head height): the foot points along +Y
float3 p = P / max(Scale, 0.5);
float out_side = N.x * sign(p.x);                     // > 0 on the outside of each foot
float3 c = BootColor; float rough = 0.32;
bool sole = N.z < -0.45 || (p.z < 0.6 && N.z < 0.3 && abs(N.y) < 0.6);  // underneath only: the toe cap keeps the upper colour
bool heel = p.y < -2.5 && p.z < 7.5;
bool laces = N.z > 0.55 && p.y > -0.5 && p.y < 9.0 && abs(N.x) < 0.5;
float band = p.z - 0.32 * p.y;                         // a swept stripe along the outside, rising toward the heel
bool stripe = out_side > 0.35 && band > 2.4 && band < 4.4 && p.y > -4.0 && p.y < 10.0;
if (heel) c = BootColor * 0.55;
if (stripe) c = StripeColor;
if (laces && frac(p.y * 0.9) < 0.32) c = LaceColor;
if (sole) { c = SoleColor; rough = 0.6; }
return float4(c, rough);
"""


def fresh(path, cls, factory):
    if eal.does_asset_exist(path): eal.delete_asset(path)
    d, n = path.rsplit("/", 1)
    return AT.create_asset(n, d, cls, factory)


def flat(name, color, rough, spec):
    m = fresh("%s/%s" % (BALL, name), unreal.Material, unreal.MaterialFactoryNew())
    c = MEL.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, 0); c.set_editor_property("constant", unreal.LinearColor(*color, 1))
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    for prop, v, y in ((unreal.MaterialProperty.MP_ROUGHNESS, rough, 120), (unreal.MaterialProperty.MP_SPECULAR, spec, 200)):
        k = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -400, y); k.set_editor_property("r", v)
        MEL.connect_material_property(k, "", prop)
    MEL.recompile_material(m); eal.save_loaded_asset(m); return m


def shadow_material():
    m = fresh(BALL + "/M_BallShadow", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    uv = MEL.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -700, 0)
    st = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -700, 120)
    st.set_editor_property("parameter_name", "Strength"); st.set_editor_property("default_value", 0.5)
    cu = MEL.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 0)
    cu.set_editor_property("code", "float r = length(UV - 0.5) * 2.0; return saturate(1.0 - r) * saturate(1.0 - r) * Strength;")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    ins = []
    for n in ("UV", "Strength"):
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", n); ins.append(ci)
    cu.set_editor_property("inputs", ins)
    MEL.connect_material_expressions(uv, "", cu, "UV"); MEL.connect_material_expressions(st, "", cu, "Strength")
    blk = MEL.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, -120); blk.set_editor_property("constant", unreal.LinearColor(0, 0, 0, 1))
    MEL.connect_material_property(blk, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(cu, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(m); eal.save_loaded_asset(m)


def import_ball():
    fbx = os.path.normpath(os.path.join(D, "..", "Blender", "SM_Ball.fbx"))
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", fbx); t.set_editor_property("destination_path", BALL); t.set_editor_property("destination_name", "SM_Ball")
    t.set_editor_property("automated", True); t.set_editor_property("replace_existing", True); t.set_editor_property("save", True)
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True); ui.set_editor_property("import_materials", False); ui.set_editor_property("import_textures", False)
    ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
    ui.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
    t.set_editor_property("options", ui)
    AT.import_asset_tasks([t])
    sm = unreal.load_asset(BALL + "/SM_Ball")
    mats = {"Panel": flat("M_BallPanel", (0.82, 0.82, 0.8), 0.3, 0.6), "Accent": flat("M_BallAccent", (0.015, 0.035, 0.16), 0.32, 0.6),
            "Seam": flat("M_BallSeam", (0.04, 0.04, 0.045), 0.7, 0.3)}
    for i, s in enumerate(sm.get_editor_property("static_materials")):
        for k, m in mats.items():
            if k in str(s.material_slot_name): sm.set_material(i, m)
    eal.save_loaded_asset(sm)
    b = sm.get_bounding_box()
    return "SM_Ball bounds %s .. %s" % (b.min, b.max)


def boot_material():
    m = fresh(BALL + "/M_Boot", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)
    pos = MEL.create_material_expression(m, unreal.MaterialExpressionPreSkinnedPosition, -1200, 0)
    nrm = MEL.create_material_expression(m, unreal.MaterialExpressionPreSkinnedNormal, -1200, 100)
    cu = MEL.create_material_expression(m, unreal.MaterialExpressionCustom, -500, 0)
    cu.set_editor_property("code", BOOT); cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    names = ["P", "N", "Scale", "BootColor", "SoleColor", "StripeColor", "LaceColor"]
    ins = []
    for n in names:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", n); ins.append(ci)
    cu.set_editor_property("inputs", ins)
    vi = MEL.create_material_expression(m, unreal.MaterialExpressionVertexInterpolator, -900, 0)
    MEL.connect_material_expressions(pos, "", vi, ""); MEL.connect_material_expressions(vi, "", cu, "P")
    vn = MEL.create_material_expression(m, unreal.MaterialExpressionVertexInterpolator, -900, 100)
    MEL.connect_material_expressions(nrm, "", vn, ""); MEL.connect_material_expressions(vn, "", cu, "N")
    sc = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -900, 200)
    sc.set_editor_property("parameter_name", "Scale"); sc.set_editor_property("default_value", 1.0); MEL.connect_material_expressions(sc, "", cu, "Scale")
    y = 300
    for n, c in (("BootColor", (0.02, 0.02, 0.02)), ("SoleColor", (0.85, 0.85, 0.85)), ("StripeColor", (0.9, 0.9, 0.9)), ("LaceColor", (0.9, 0.9, 0.9))):
        e = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -1100, y); y += 110
        e.set_editor_property("parameter_name", n); e.set_editor_property("default_value", unreal.LinearColor(*c, 1))
        k = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -900, y - 110)
        for ch, v in (("r", True), ("g", True), ("b", True), ("a", False)): k.set_editor_property(ch, v)
        MEL.connect_material_expressions(e, "", k, ""); MEL.connect_material_expressions(k, "", cu, n)
    rgb = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -250, -60)
    for ch, v in (("r", True), ("g", True), ("b", True), ("a", False)): rgb.set_editor_property(ch, v)
    al = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -250, 60)
    for ch, v in (("r", False), ("g", False), ("b", False), ("a", True)): al.set_editor_property(ch, v)
    MEL.connect_material_expressions(cu, "", rgb, ""); MEL.connect_material_expressions(cu, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_ROUGHNESS)
    sp = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -250, 160); sp.set_editor_property("r", 0.6)
    MEL.connect_material_property(sp, "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.recompile_material(m); eal.save_loaded_asset(m)
    return m


def first(r, typ):
    if isinstance(r, typ): return r
    for x in (r if isinstance(r, tuple) else ()):
        if isinstance(x, typ): return x


def make_boots(group, name, mat):
    root = "/Game/Footie/MetaHumans/%s/%s/" % (group, name)
    body = unreal.load_asset(root + "Body/SKM_%s_BodyMesh" % name)
    if not body: return "%s: no body" % name
    dm = unreal.DynamicMesh()
    AU.copy_mesh_from_skeletal_mesh(body, dm, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    pos = LS.convert_vector_list_to_array(first(GS.get_all_vertex_positions(dm, False), unreal.GeometryScriptVectorList))
    tris = LS.convert_triangle_list_to_array(first(GS.get_all_triangle_indices(dm, False), unreal.GeometryScriptTriangleList))
    # everything above the ankle goes; what is left is the two feet
    cut = [i for i, t in enumerate(tris) if max(pos[t.x].z, pos[t.y].z, pos[t.z].z) > 12.5]
    unreal.GeometryScript_MeshEdits.delete_triangles_from_mesh(dm, LS.convert_array_to_index_list(cut))
    # A closed shoe for each foot: the convex hull of the foot (so no toes, a flat sole and no gap under the
    # arch), remeshed evenly and smoothed into a rounded toe box, then a thin offset so it clears the foot.
    # The hull loses the skinning, so the foot's bone weights are transferred back by closest point:
    # the boot still bends at the ball of the foot and follows the ankle.
    boot = unreal.DynamicMesh()
    for side in (-1, 1):
        foot = unreal.DynamicMesh()
        unreal.GeometryScript_MeshEdits.append_mesh(foot, dm, unreal.Transform())
        fp = LS.convert_vector_list_to_array(first(GS.get_all_vertex_positions(foot, False), unreal.GeometryScriptVectorList))
        ft = LS.convert_triangle_list_to_array(first(GS.get_all_triangle_indices(foot, False), unreal.GeometryScriptTriangleList))
        other = [i for i, t in enumerate(ft) if (fp[t.x].x + fp[t.y].x + fp[t.z].x) * side < 0]
        unreal.GeometryScript_MeshEdits.delete_triangles_from_mesh(foot, LS.convert_array_to_index_list(other))
        hull = unreal.DynamicMesh()
        ho = unreal.GeometryScriptConvexHullOptions(); ho.prefilter_vertices = False
        unreal.GeometryScript_Containment.compute_mesh_convex_hull(foot, hull, unreal.GeometryScriptMeshSelection(), ho)
        ro = unreal.GeometryScriptRemeshOptions(); ro.remesh_iterations = 20; ro.reproject_to_input_mesh = True
        uo = unreal.GeometryScriptUniformRemeshOptions(); uo.target_type = unreal.GeometryScriptUniformRemeshTargetType.TARGET_EDGE_LENGTH; uo.target_edge_length = 0.55
        unreal.GeometryScript_Remeshing.apply_uniform_remesh(hull, ro, uo)
        so = unreal.GeometryScriptIterativeMeshSmoothingOptions(); so.num_iterations = 18; so.alpha = 0.3
        unreal.GeometryScript_MeshDeformers.apply_iterative_smoothing_to_mesh(hull, unreal.GeometryScriptMeshSelection(), so)
        oo = unreal.GeometryScriptMeshOffsetOptions(); oo.offset_distance = 0.55; oo.fixed_boundary = False
        unreal.GeometryScript_MeshModeling.apply_mesh_offset(hull, oo)
        unreal.GeometryScript_MeshEdits.append_mesh(boot, hull, unreal.Transform())
    wo = unreal.GeometryScriptTransferBoneWeightsOptions()
    wo.transfer_method = unreal.TransferBoneWeightsMethod.CLOSEST_POINT_ON_SURFACE
    unreal.GeometryScript_BoneWeights.transfer_bone_weights_from_mesh(dm, boot, wo)
    dm = boot
    unreal.GeometryScript_Normals.recompute_normals(dm, unreal.GeometryScriptCalculateNormalsOptions())
    path = root + "SKM_%s_Boots" % name
    if eal.does_asset_exist(path): eal.delete_asset(path)
    co = unreal.GeometryScriptCreateNewSkeletalMeshAssetOptions()
    co.enable_recompute_normals = False; co.enable_recompute_tangents = True
    try: co.materials = {"Boot": mat}
    except Exception:  # noqa: BLE001 - older layout
        co.set_editor_property("materials", [mat])
    r = unreal.GeometryScript_NewAssetUtils.create_new_skeletal_mesh_asset_from_mesh(dm, body.get_editor_property("skeleton"), path, co)
    skm = first(r, unreal.SkeletalMesh)
    if skm:
        mats = skm.get_editor_property("materials")
        for sm in mats: sm.set_editor_property("material_interface", mat)
        skm.set_editor_property("materials", mats)
        eal.save_loaded_asset(skm)
    return "%s: removed %d of %d tris, boots %s" % (name, len(cut), len(tris), "ok" if skm else "FAILED %s" % (r,))


try:
    only_boots = os.path.exists(os.path.join(D, "boots_only.flag"))
    if not only_boots:
        shadow_material()
        out.append(import_ball())
    mat = boot_material() if not only_boots else unreal.load_asset(BALL + "/M_Boot")
    for group in ("Players", "Keepers"):
        for p in sorted(eal.list_assets("/Game/Footie/MetaHumans/" + group, False, True)):
            n = p.rstrip("/").split("/")[-1]
            if n.startswith("MHC_"): out.append(make_boots(group, n, mat))
    out.append("ALL DONE")
except Exception:
    out.append(traceback.format_exc())
open(os.path.join(D, "make_ball_and_boots.log"), "w").write("\n".join(str(x) for x in out) + "\n")
