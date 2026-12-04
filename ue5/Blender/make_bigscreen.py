"""Blender (background): models the stadium big screen and exports SM_BigScreen.fbx next to this script.
  blender --background --factory-startup --python make_bigscreen.py
Units: metres, +Y is the way the screen faces (it is turned toward the pitch in the game). Three material slots:
Frame (dark housing), Screen (the LED face, UV 0..1 across it), Steel (the lattice legs and walkway)."""
import math, os, bpy, bmesh
from mathutils import Vector, Matrix

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "SM_BigScreen.fbx")
bpy.ops.wm.read_factory_settings(use_empty=True)
mats = {n: bpy.data.materials.new(n) for n in ("Frame", "Screen", "Steel")}
W, H, D = 16.0, 9.0, 1.4          # LED face 16 x 9 m, housing depth
B = 0.45                          # bezel
BASE = 14.0                       # bottom of the housing above the feet
bm = bmesh.new()
uvl = bm.loops.layers.uv.new("UVMap")
slot = {n: i for i, n in enumerate(mats)}


def box(c, s, mat, rot=None):
    m = Matrix.Translation(Vector(c)) @ (rot or Matrix.Identity(4)) @ Matrix.Diagonal((s[0], s[1], s[2], 1))
    r = bmesh.ops.create_cube(bm, size=1.0, matrix=m)
    for f in {f for v in r["verts"] for f in v.link_faces}: f.material_index = slot[mat]
    return r


def beam(a, b, r, mat="Steel"):
    a, b = Vector(a), Vector(b); d = b - a
    rot = d.to_track_quat("Z", "Y").to_matrix().to_4x4()
    box((a + b) / 2, (r, r, d.length), mat, rot)


# housing with a recessed LED face
cz = BASE + H / 2 + B
box((0, -D / 2, cz), (W + 2 * B, D, H + 2 * B), "Frame")
# the face: a separate quad just proud of the housing front, with 0..1 UVs
vs = [bm.verts.new(p) for p in ((-W / 2, 0.02, cz - H / 2), (W / 2, 0.02, cz - H / 2), (W / 2, 0.02, cz + H / 2), (-W / 2, 0.02, cz + H / 2))]
f = bm.faces.new((vs[0], vs[3], vs[2], vs[1])); f.material_index = slot["Screen"]
for loop in f.loops:
    co = loop.vert.co; loop[uvl].uv = ((co.x + W / 2) / W, (co.z - (cz - H / 2)) / H)
# sun hood over the top and a lip of lamps
box((0, 0.5, cz + H / 2 + B + 0.15), (W + 2 * B + 0.4, 1.4, 0.3), "Frame")
for i in range(9):
    box((-W / 2 + i * W / 8, 1.0, cz + H / 2 + B - 0.05), (0.5, 0.35, 0.25), "Steel")
# back service walkway with a rail
box((0, -D - 0.7, BASE - 0.1), (W + 1.5, 1.4, 0.15), "Steel")
for x in (-1, 1):
    beam((x * (W / 2 + 0.7), -D - 1.35, BASE), (x * (W / 2 + 0.7), -D - 1.35, BASE + 1.1), 0.06)
beam((-W / 2 - 0.7, -D - 1.35, BASE + 1.1), (W / 2 + 0.7, -D - 1.35, BASE + 1.1), 0.06)
# two lattice legs: four chords each, braced every 2 m, splayed slightly at the feet
for lx in (-W / 2 + 2.5, W / 2 - 2.5):
    top = [Vector((lx + sx * 0.6, -D / 2 + sy * 0.5, BASE)) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    bot = [Vector((lx + sx * 1.1, -D / 2 + sy * 0.9, 0.0)) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    for t, b_ in zip(top, bot): beam(b_, t, 0.22)
    n = 7
    for k in range(n + 1):
        u = k / n; ring = [b_.lerp(t, u) for t, b_ in zip(top, bot)]
        for i in range(4): beam(ring[i], ring[(i + 1) % 4], 0.08)
        if k < n:
            nxt = [b_.lerp(t, (k + 1) / n) for t, b_ in zip(top, bot)]
            for i in range(4): beam(ring[i] if k % 2 else ring[(i + 1) % 4], nxt[(i + 1) % 4] if k % 2 else nxt[i], 0.06)
    box((lx, -D / 2, 0.15), (2.8, 2.4, 0.3), "Frame")   # footing
# cross girder under the housing
beam((-W / 2 - 0.2, -D / 2, BASE - 0.3), (W / 2 + 0.2, -D / 2, BASE - 0.3), 0.5)

me = bpy.data.meshes.new("SM_BigScreen"); bm.normal_update(); bm.to_mesh(me); bm.free()
for m in mats.values(): me.materials.append(m)
ob = bpy.data.objects.new("SM_BigScreen", me); bpy.context.scene.collection.objects.link(ob)
# flat-shaded hard surface
for p in me.polygons: p.use_smooth = False
bpy.ops.export_scene.fbx(filepath=OUT, use_selection=False, apply_unit_scale=True, global_scale=1.0, axis_forward="Y", axis_up="Z",
                         mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False)
print("EXPORTED", OUT, len(me.vertices), "verts", len(me.polygons), "faces")
