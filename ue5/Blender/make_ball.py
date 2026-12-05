"""Blender (background): a match ball, SM_Ball.fbx next to this script.
  blender --background --factory-startup --python make_ball.py
A 32-panel ball (12 pentagons, 20 hexagons) on a 22 cm sphere with recessed seams between the panels.
Material slots: Panel (hexagons), Accent (pentagons), Seam."""
import math, os, bpy, bmesh

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "SM_Ball.fbx")
R, GROOVE = 0.11, 0.0016
bpy.ops.wm.read_factory_settings(use_empty=True)
mats = [bpy.data.materials.new(n) for n in ("Panel", "Accent", "Seam")]
bm = bmesh.new()
bmesh.ops.create_icosphere(bm, subdivisions=0, radius=R)
# truncate every vertex a third of the way along its edges: 12 pentagons + 20 hexagons
bmesh.ops.bevel(bm, geom=list(bm.verts), offset=33.3333, offset_type="PERCENT", affect="VERTICES", segments=1)
for f in bm.faces: f.material_index = 1 if len(f.verts) == 5 else 0
# seams: inset each panel; the thin ring faces become the stitched seam
panels = list(bm.faces)
res = bmesh.ops.inset_individual(bm, faces=panels, thickness=0.0016, depth=0.0, use_even_offset=True)
for f in res["faces"]: f.material_index = 2
# fan each panel from its centre so it can bend with the sphere
bmesh.ops.poke(bm, faces=[f for f in bm.faces if f.material_index != 2])
# round it: subdivide twice and push every vertex onto the sphere (seam floor a little lower)
for _ in range(2):
    bmesh.ops.subdivide_edges(bm, edges=list(bm.edges), cuts=1, use_grid_fill=True)
bmesh.ops.triangulate(bm, faces=list(bm.faces))
for v in bm.verts:
    seam_only = all(f.material_index == 2 for f in v.link_faces)
    v.co = v.co.normalized() * (R - (GROOVE if seam_only else 0.0))
me = bpy.data.meshes.new("SM_Ball"); bm.normal_update(); bm.to_mesh(me); bm.free()
for m in mats: me.materials.append(m)
for p in me.polygons: p.use_smooth = True
ob = bpy.data.objects.new("SM_Ball", me); bpy.context.scene.collection.objects.link(ob)
# spherical UVs (for any printed graphics later)
uv = me.uv_layers.new(name="UVMap")
for loop in me.loops:
    c = me.vertices[loop.vertex_index].co.normalized()
    uv.data[loop.index].uv = (0.5 + math.atan2(c.y, c.x) / (2 * math.pi), 0.5 + math.asin(max(-1, min(1, c.z))) / math.pi)
bpy.ops.export_scene.fbx(filepath=OUT, use_selection=False, apply_unit_scale=True, axis_forward="Y", axis_up="Z", mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False)
print("EXPORTED", OUT, len(me.vertices), "verts", len(me.polygons), "tris",
      {m.name: sum(1 for p in me.polygons if p.material_index == i) for i, m in enumerate(mats)})
