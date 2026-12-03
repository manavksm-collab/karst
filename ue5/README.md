# FOOTie: Unreal Engine 5 port

An 11-a-side football match for UE5. It is a C++ port of the browser game in `../soccer`, with the same ball physics, AI and rules, and it uses UE5 characters and real motion capture. All teams and players are fictional.

Status: **code complete but never compiled.** It was written without access to the Unreal Engine or a compiler, so expect a few compile errors on the first build. They should be small fixes, such as an API name that differs between 5.x versions.

| Path | What it is |
|---|---|
| `Plugins/FootieGame/` | The game, as a C++ runtime plugin: match engine, ball, footballer character, game mode, player controller and HUD. |
| `Mocap/` | 13 CMU motion-capture clips converted to FBX (meters, 30 fps): `CMU_Skeleton.fbx` (reference skeleton and proxy mesh), plus Idle, Walk, Jog, Run, Sprint, six kicks and a header jump. |
| `Tools/bvh_to_fbx.py` | The Blender (bpy) script that produced `Mocap/`. |

## Setup
1. **Content.** In your project (FOOTie): Add Feature or Content Pack, then Third Person. This provides the `SKM_Manny` and `SKM_Quinn` mannequins and their Anim Blueprint, which the plugin uses by default.
2. **Plugin.** Copy `Plugins/FootieGame` into `FOOTie/Plugins/`. A Blueprint-only project first needs a C++ class (Tools, then New C++ Class, then any class) so Unreal generates the Visual Studio solution. Then build from Visual Studio, or reopen the editor and accept the rebuild. You need Visual Studio 2022 with the "Game development with C++" workload.
3. **Level.** Open your level with the landscape bowl. In World Settings, set GameMode Override to `FootieGameMode`.
4. **Pitch.** Place a `FootieMatch` actor (Place Actors panel, search "Footie") on the floor of the bowl. On Play it traces the ground and builds a 105 × 68 m pitch with lines and goals at the highest ground point under it. It then spawns 22 players and a broadcast camera. If you skip this step, the game mode spawns the match at the first PlayerStart.
5. **Play.** Press Play.

| Keyboard | Gamepad | Action |
|---|---|---|
| WASD / arrows | Left stick | Move (relative to the camera) |
| Shift | RT | Sprint |
| J / Space | A | Pass. Defending: tackle |
| K (hold) | B | Shoot (hold for power). Defending: tackle |
| L | Y | Through ball. Defending: hold to call a teammate to press |
| I (hold) | X | Lob or cross |
| E + K | RB + B | Finesse shot |
| E | LT | Jockey |
| Q | LB | Switch player |
| C | Back | Camera: broadcast, tele, behind the player |
| Esc / P | Start | Pause |

## Making the players look real
The `FootieMatch` actor's details panel has a **Footie | Characters** section:

- **PlayerMeshes:** any humanoid skeletal meshes on the UE5 skeleton, such as MetaHumans (exported bodies) or kit models. Players cycle through the list. Each player's materials get the shirt colour through the first parameter found among `Tint`, `Paint Tint`, `BaseColor`, `Base Color`, `Color` and `ShirtColor`, so add one of those to your kit material.
- **PlayerAnimClass:** the locomotion Anim Blueprint. It needs a `DefaultSlot` slot node (the Third Person one has it) so that kicks can play.
- **Kick animations** (KickPass, KickShot, KickPower, KickCross, KickThrough, KickClear): retarget them from `Mocap/` as described below. **KickContactTime** is the moment, in seconds into each clip, when the foot meets the ball. The trimmed clips are all about 0.8 s.

Without kick animations the game still plays, but players strike the ball with no leg motion.

## Retargeting the mocap
1. Import `Mocap/CMU_Skeleton.fbx` as a Skeletal Mesh. This creates the CMU skeleton.
2. Import the `A_*.fbx` files as animations onto that skeleton (skip importing their meshes).
3. Create an IK Rig for the CMU skeleton, with chains for spine, head, arms and legs, and the hips as the retarget root. Use the IK Retargeter, with the UE5 mannequin's own IK Rig as the target, to export the clips onto SKM_Manny or a MetaHuman.
4. Assign the retargeted `A_Kick_*` clips to the match actor's kick slots.

## How it works
- `FootieMatch` runs everything in "pitch space": meters, with the origin at the centre spot. It steps at a fixed 120 Hz and converts to world space only for rendering. Footballers are regular `ACharacter`s with CharacterMovement, steered by the match.
- `FootieBall` integrates gravity, quadratic drag, Magnus swerve, bounces, rolling friction, posts, crossbar and net. Its trajectory solvers aim shots and lofted passes.
- The AI (team shape, support, runs, pressing, marking, carrier decisions, goalkeeping) and the rules (throw-ins, corners, goal kicks, fouls, penalties, offside, halves with stoppage time) are ported from `../soccer/src/ai.js` and `match.js`.
- Settings on the actor: Home and Away teams (names, colours, players with ratings and formation anchors), match length, difficulty, CPU-vs-CPU autoplay, and grass colours.

Motion data: CMU Graphics Lab Motion Capture Database (mocap.cs.cmu.edu), created with funding from NSF EIA-0196217.
