# FOOTie: Unreal Engine 5 port (work in progress)

Status: **incomplete, does not compile yet.** `FootieMatch.cpp`, the game mode, the player controller and the HUD are still to be written.

| Path | State |
|---|---|
| `Mocap/` | Done. 13 CMU motion-capture clips converted to FBX (meters, Z-up, 30 fps): `CMU_Skeleton.fbx` (reference skeleton and proxy mesh), plus Idle, Walk, Jog, Run, Sprint, six kicks and a header jump. |
| `Tools/bvh_to_fbx.py` | Done. The Blender (bpy) script that produced `Mocap/`. |
| `Plugins/FootieGame/` | Partial. Plugin descriptor, build rules, types, ball physics (`FootieBall`), footballer character (`FootiePlayer`) and the match header. |

## Using the mocap in Unreal (works today)
1. Import `Mocap/CMU_Skeleton.fbx` as a Skeletal Mesh. This creates the CMU skeleton.
2. Import the `A_*.fbx` files as animations onto that skeleton (skip importing their meshes).
3. Create an IK Rig for the CMU skeleton and use the IK Retargeter to retarget the clips onto the UE5 mannequin (SKM_Manny) or a MetaHuman body.

Motion data: CMU Graphics Lab Motion Capture Database (mocap.cs.cmu.edu), created with funding from NSF EIA-0196217.
