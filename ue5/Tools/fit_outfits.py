"""Tighten each footballer's outfit (shirt + shorts) towards its body: a fitted match-jersey cut.
fit_args.json: {"chars": ["Players/MHC_Cameron", ...], "shirt": 0.8, "shorts": 0.3, "gap": 0.45}
Backs every outfit up to /Game/_Backup/Outfits first (once) so the fit can be redone or undone."""
import json, math, os, time, traceback
import unreal
D = os.path.dirname(os.path.abspath(__file__)); LOG = os.path.join(D, "fit_outfits.log"); lines = []
GS = unreal.GeometryScript_MeshQueries; SP = unreal.GeometryScript_MeshSpatial; LS = unreal.GeometryScript_List
AU = unreal.GeometryScript_AssetUtils; eal = unreal.EditorAssetLibrary


def log(m):
    lines.append(str(m)); open(LOG, "w").write("\n".join(lines) + "\n")


def first(r, typ):
    if isinstance(r, typ): return r
    for x in (r if isinstance(r, tuple) else ()):
        if isinstance(x, typ): return x
    return None


def smooth01(a, b, x):
    t = max(0.0, min(1.0, (x - a) / (b - a))); return t * t * (3 - 2 * t)


def body_in_outfit_space(body, outfit):
    """Re-pose the body mesh from its own bind pose into the outfit's bind pose through the shared bones."""
    BW = unreal.GeometryScript_BoneWeights; prof = unreal.GeometryScriptBoneWeightProfile()
    def bones(dm):
        r = BW.get_all_bones_info(dm)
        for x in (r if isinstance(r, tuple) else (r,)):
            if isinstance(x, (list, unreal.Array)): return list(x)
        return []
    ob = {str(b.name): b.world_transform for b in bones(outfit)}
    xf = {}
    for i, b in enumerate(bones(body)):
        if str(b.name) in ob: xf[i] = b.world_transform.inverse() * ob[str(b.name)]
    pos = LS.convert_vector_list_to_array(first(GS.get_all_vertex_positions(body, False), unreal.GeometryScriptVectorList))
    out = []; miss = 0
    for vid, v in enumerate(pos):
        r = BW.get_vertex_bone_weights(body, vid, prof); ws = []
        for x in (r if isinstance(r, tuple) else (r,)):
            if isinstance(x, (list, unreal.Array)): ws = list(x)
        acc = unreal.Vector(0, 0, 0); tw = 0.0
        for w in ws:
            t = xf.get(w.bone_index)
            if t is None or w.weight <= 0: continue
            acc = acc + t.transform_location(v) * w.weight; tw += w.weight
        if tw <= 0: out.append(v); miss += 1
        else: out.append(acc * (1.0 / tw))
    unreal.GeometryScript_MeshEdits.set_all_mesh_vertex_positions(body, LS.convert_array_to_vector_list(out))
    return miss


def full_body(name):
    """The whole body (built ones have the torso under the shirt removed): from the MetaHuman source's editor preview."""
    sub = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
    ch = unreal.load_asset("/Game/Footie/MetaHumans/Source/%s" % name)
    added = sub.try_add_object_to_edit(ch)
    a = sub.spawn_meta_human_actor(ch, True)
    try:
        for c in a.get_components_by_class(unreal.SkeletalMeshComponent):
            if c.get_name() == "Body":
                dm = unreal.DynamicMesh()
                AU.copy_mesh_from_skeletal_mesh(c.get_skeletal_mesh_asset(), dm, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
                return dm
    finally:
        a.destroy_actor()
        if added: sub.remove_object_to_edit(ch)
    raise RuntimeError("no body component for %s" % name)


def fit_lod(skm, src, lod, body, bvh, built, bvh2, shirt_ids, A):
    dm = unreal.DynamicMesh()
    ro = unreal.GeometryScriptMeshReadLOD(); ro.lod_index = lod
    AU.copy_mesh_from_skeletal_mesh(src, dm, unreal.GeometryScriptCopyMeshFromAssetOptions(), ro)
    pos = LS.convert_vector_list_to_array(first(GS.get_all_vertex_positions(dm, False), unreal.GeometryScriptVectorList))
    tris = LS.convert_triangle_list_to_array(first(GS.get_all_triangle_indices(dm, False), unreal.GeometryScriptTriangleList))
    mids = LS.convert_index_list_to_array(first(unreal.GeometryScript_Materials.get_all_triangle_material_i_ds(dm), unreal.GeometryScriptIndexList))
    n = len(pos); shirt = [False] * n
    for t, m in zip(tris, mids):
        if m in shirt_ids: shirt[t.x] = shirt[t.y] = shirt[t.z] = True
    hem = min([pos[i].z for i in range(n) if shirt[i]] or [95.0])  # the shirt's bottom edge
    opts = unreal.GeometryScriptSpatialQueryOptions()

    def nearest(mesh, tree, p):
        r = first(SP.find_nearest_point_on_mesh(mesh, tree, p, opts), unreal.GeometryScriptTrianglePoint)
        if not r or not r.valid: return None
        return r.position, first(GS.get_triangle_face_normal(mesh, r.triangle_id), unreal.Vector)

    def collar(v):
        th = math.atan2(v.x, v.y + 0.25)
        return smooth01(A["collar0"], A["collar1"], 159.0 - 1.9 * math.cos(th) - 1.3 * math.cos(2 * th) - v.z)

    def skin_near(v):  # body skin that is still drawn (arms, legs): keep the cloth off it
        q = nearest(built, bvh2, v)
        return 0.0 if not q else 1.0 - smooth01(2.0, 9.0, (v - q[0]).length())

    disp = [(0.0, 0.0, 0.0)] * n; keep = [1.0] * n
    for i, v in enumerate(pos):
        q = nearest(body, bvh, v)
        if not q: continue
        p, nr = q; d = v - p; dist = d.length()
        if dist < 1e-3 or d.dot(nr) < 0: continue
        k = skin_near(v)
        if shirt[i]:
            keep[i] = collar(v) * smooth01(hem + 3.0, hem + 16.0, v.z)  # untucked: the hem stays loose over the shorts
            f = A["shirt"] * (1 - 0.55 * k); g = A["gap"] + 0.9 * k
        else:
            f = A["shorts"] * (1.0 - smooth01(-3.0, 0.0, v.z - A["waist"])); g = A["gap"] + 0.5 + 0.6 * k
        f *= keep[i]
        if dist <= g or f <= 0: continue
        nd = dist - f * (dist - g); s_ = nd / dist
        disp[i] = (d.x * (s_ - 1), d.y * (s_ - 1), d.z * (s_ - 1))
    # spatial smoothing (not along edges): the inner and outer layers of hems and collars move together
    R = A["radius"]; sig2 = (R * 0.5) ** 2; cell = {}
    key = lambda p: (int(math.floor(p.x / R)), int(math.floor(p.y / R)), int(math.floor(p.z / R)))
    for i, v in enumerate(pos): cell.setdefault(key(v), []).append(i)
    sm = [None] * n
    for i, v in enumerate(pos):
        kx, ky, kz = key(v); sx = sy = sz = sw = 0.0
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for j in cell.get((kx + dx, ky + dy, kz + dz), ()):
                        u = pos[j]; d2 = (u.x - v.x) ** 2 + (u.y - v.y) ** 2 + (u.z - v.z) ** 2
                        if d2 > R * R: continue
                        w = math.exp(-d2 / sig2); q = disp[j]
                        sx += q[0] * w; sy += q[1] * w; sz += q[2] * w; sw += w
        c = keep[i]  # the collar rim itself never moves
        sm[i] = (sx / sw * c, sy / sw * c, sz / sw * c)
    tv = [1.0] * n
    for i, v in enumerate(pos):
        dd = sm[i]
        if abs(dd[0]) + abs(dd[1]) + abs(dd[2]) < 1e-4: continue
        def sgap(mesh, tree, w):
            q = nearest(mesh, tree, w)
            if not q: return 99.0
            d = w - q[0]; return d.length() if d.dot(q[1]) >= 0 else -d.length()
        g0 = [sgap(body, bvh, v), sgap(built, bvh2, v)]
        for t in (1.0, 0.75, 0.5, 0.25, 0.0):
            w = unreal.Vector(v.x + dd[0] * t, v.y + dd[1] * t, v.z + dd[2] * t); ok = True
            for k, (mesh, tree, gap) in enumerate(((body, bvh, 0.3), (built, bvh2, 0.6))):
                if sgap(mesh, tree, w) < min(gap, g0[k]): ok = False; break  # only a gap the move itself closes counts
            if ok: break
        tv[i] = t
    # the back-off is the least of a 1.2 cm neighbourhood, so layers lying together stay together
    R2 = 1.2; out = []; backed = 0
    for i, v in enumerate(pos):
        kx, ky, kz = key(v); t = tv[i]
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for j in cell.get((kx + dx, ky + dy, kz + dz), ()):
                        if tv[j] < t and (pos[j] - v).length() < R2: t = tv[j]
        if t < 1.0: backed += 1
        dd = sm[i]; out.append(unreal.Vector(v.x + dd[0] * t, v.y + dd[1] * t, v.z + dd[2] * t))
    unreal.GeometryScript_MeshEdits.set_all_mesh_vertex_positions(dm, LS.convert_array_to_vector_list(out))
    unreal.GeometryScript_Normals.recompute_normals(dm, unreal.GeometryScriptCalculateNormalsOptions())
    co = unreal.GeometryScriptCopyMeshToAssetOptions()
    co.replace_materials = False; co.use_original_vertex_order = True; co.enable_recompute_tangents = True; co.emit_transaction = False
    wo = unreal.GeometryScriptMeshWriteLOD(); wo.lod_index = lod
    r = AU.copy_mesh_to_skeletal_mesh(dm, skm, co, wo)
    moved = sum(1 for x in sm if abs(x[0]) + abs(x[1]) + abs(x[2]) > 0.05)
    return "lod%d verts %d moved %d backed-off %d -> %s" % (lod, n, moved, backed, first(r, unreal.GeometryScriptOutcomePins))


try:
    A = {"shirt": 0.8, "shorts": 0.3, "gap": 0.45, "radius": 4.0, "waist": 99.0, "collar0": 2.5, "collar1": 8.0}
    A.update(json.load(open(os.path.join(D, "fit_args.json"))))
    for ch in A["chars"]:
        t0 = time.time(); group, name = ch.split("/")
        root = "/Game/Footie/MetaHumans/%s/%s/" % (group, name)
        src = root + "Clothing/%s_Outfits" % name; bak = "/Game/_Backup/Outfits/%s_Outfits" % name
        if not eal.does_asset_exist(bak): eal.duplicate_asset(src, bak)
        skm = unreal.load_asset(src); body_skm = unreal.load_asset(root + "Body/SKM_%s_BodyMesh" % name)
        if A.get("restore"):
            bk = unreal.load_asset(bak)
            for lod in range(4):
                dm = unreal.DynamicMesh(); ro = unreal.GeometryScriptMeshReadLOD(); ro.lod_index = lod
                AU.copy_mesh_from_skeletal_mesh(bk, dm, unreal.GeometryScriptCopyMeshFromAssetOptions(), ro)
                co = unreal.GeometryScriptCopyMeshToAssetOptions(); co.replace_materials = False; co.use_original_vertex_order = True
                wo = unreal.GeometryScriptMeshWriteLOD(); wo.lod_index = lod; AU.copy_mesh_to_skeletal_mesh(dm, skm, co, wo)
            eal.save_loaded_asset(skm); log("%s restored" % name); continue
        if A.get("from_backup"): skm_src = unreal.load_asset(bak)
        body = full_body(name)
        log("%s full body verts %d bounds %s" % (name, GS.get_vertex_count(body), GS.get_mesh_bounding_box(body)))
        if A.get("dry"): continue
        bvh = first(SP.build_bvh_for_mesh(body), unreal.GeometryScriptDynamicMeshBVH)
        built = unreal.DynamicMesh()
        AU.copy_mesh_from_skeletal_mesh(body_skm, built, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
        bvh2 = first(SP.build_bvh_for_mesh(built), unreal.GeometryScriptDynamicMeshBVH)
        mats = skm.materials
        shirt_ids = set(i for i, m in enumerate(mats) if "Shirt" in str(m.material_slot_name))
        nl = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).get_lod_count(skm)
        for lod in range(nl):
            log("%s %s" % (name, fit_lod(skm, unreal.load_asset(bak), lod, body, bvh, built, bvh2, shirt_ids, A)))
        eal.save_loaded_asset(skm)
        log("%s done in %.1fs" % (name, time.time() - t0))
    log("ALL DONE")
except Exception:
    log(traceback.format_exc())
