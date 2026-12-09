# FOOTie: Unreal Engine 5 port

An 11-a-side football match for UE5. It is a C++ port of the browser game in `../soccer`, with the same ball physics, AI and rules, and it uses UE5 characters and real motion capture. All teams and players are fictional.

Status: builds and plays in UE 5.8 (tested with the Third Person mannequins, the retargeted mocap and a landscape bowl).

Modes: **Exhibition**, a **League season** and a **Cup**.
- **League season:** six clubs play each other home and away over 10 matchdays. The other results are simulated, and the table is saved between sessions.
- **Cup:** four clubs are drawn into semi-finals and a final. Level ties go to a penalty shootout. When you take a kick you aim and place the shot; when you keep goal you pick a side as the kick is struck.

Choosing a club lets you set:
- its **tactic** (balanced, possession, counter-attack, direct, wing play or high press)
- **passing assistance** (assisted, semi-assisted or manual)
- difficulty and match length

A **squad sheet** shows every player's position, overall rating, playing role, strong foot, weak-foot stars and playstyles.

What's in a match: a setup screen (six fictional clubs in 4-4-2, 4-3-3 or 4-2-3-1, difficulty, length, play or watch CPU vs CPU), the full ruleset, slow-motion goal replays, half-time and full-time stats with rematch, a pause menu, generated stadium sound (crowd that swells with the play, whistles, kicks, net, woodwork, roar, "ooh", boos), and a dressed ground: nets, corner flags, advertising boards, floodlight towers and a crowd of instanced character models (Nanite, thousands of fans in their club colours) seated on the slopes around the pitch, cheering in waves round the ground when it gets loud.

The pitch is alive. The turf is one generated material:
- Mowing stripes light and darken with the viewing angle, and a slow wind sheen moves across them.
- The colour is patchy, with a fine blade grain and a worn goalmouth.
- The lines are painted into the grass.

As the match is played, the game paints a wear map over it:
- Grass flattens where players run and springs back over about 20 seconds.
- The ball and the players leave darker trails through the dew.
- Slides, kicks and keeper dives tear up soil, and the scuffs stay.

Kicks, slides, dives and hard bounces throw up grass chips and clods. Under close cameras (replays, celebrations), layers of grass blades give the turf real depth. The blades sway a little and lie flat where the grass is worn.

Two big screens, modelled in Blender, stand on the far corners at the top of the stands. They show:
- a live camera that follows the ball, with the score and clock
- a takeover on every goal, with flashing team colours, GOAL! and the scorer
- replays, cards and saves
- half-time and full-time stats
- both crests before kick-off

The on-screen scoreboard is styled like a TV broadcast:
- **Scorebug:** club crests, kit-colour bars and a live possession strip.
- **Goals:** the score pops and flashes, a goal sting names the scorer, and confetti falls.
- **Clock:** an added-time tab slides out of it.
- **Banners:** match events wipe across the screen; cards show the card itself.
- **Stats:** half-time and full-time stats build up row by row, with comparison bars.

The ball is a 32-panel match ball modelled in Blender, with recessed seams, glossy panels and navy accents. It is drawn slightly larger than life so it reads from the broadcast camera, and a soft contact shadow under it shows its height. Players wear boots built from their own feet, so the boots bend with the foot. Each boot has a coloured upper, a contrasting sole, a side stripe, laces and a darker heel, and boot colours vary through the squad.

How players move and strike:
- **Kicks:** the clip's speed follows the strike, so a side-foot pass is quick and a driven shot winds up. The contact frame still lands on the hit, in replays too. The ball is set on the striking foot's line during the wind-up.
- **Movement:** players lean into turns, forward when driving off and back when braking.

With a controller:
- **Rumble:** your passes, shots, tackles, duels and goals rumble the pad, as do shots off the woodwork.
- **Camera:** goals, rockets, saves and the woodwork jolt the broadcast camera.

Goals have round posts and crossbar, thin stanchions and a see-through mesh net with a sloping back (the ball physics follows the same net shape). The net gives: the ball stretches it and is soaked up, and the mesh bulges around the ball, then ripples back (also in replays). Keepers get set as a shot is shaped, dive high or low at full stretch, and gather the ball differently by height: a scoop, a chest catch or a high catch. The advertising boards carry invented sponsors and rotate like LED boards.

Play: hold-to-charge passing (tap for an assisted pass to feet, hold for a driven one), standing and sliding tackles, chips, finesse shots, through balls, crosses, jockeying and calling a press. The referee books reckless challenges and sends players off (a second yellow, or a dangerous lunge or professional foul), and plays advantage when the fouled side keeps the ball. At throw-ins, corners, free kicks, goal kicks and penalties the players run to their positions; the taker steps up to the ball before the restart is taken. Skill moves: drag-back, body feint (wrong-foots defenders in front), knock-on and fake shot; the AI uses them too, more often with better dribblers.

Build-up play:
- **One-two:** hold Q / LB and pass. You burst past your man, and the next pass from the player you found goes back into your path (through ball for a longer one). The CPU plays give-and-gos too, first time.
- **Call a run:** tap Q / LB on the ball. The best-placed team-mate attacks the space behind for a few seconds.
- **Match-up:** when defending, hold J / A to close the carrier down goal-side and stay with him; the stick changes the angle you show him. It nicks the ball when he lets it run off his foot. A tap of J / A next to him is still a standing tackle.
- **First touch:** hold sprint as the ball arrives for a sharp touch pushed into space, or jockey (LT) to kill it dead and pick a pass.

Passing and the ball:
- **Pass weight:** a pass is struck so it arrives at a crisp pace (about 8 m/s to feet, 9 m/s for a through ball, up to 14 m/s when held). The launch speed is solved against the ball's real rolling friction and drag.
- **Assisted passing:** the pass goes to the man you picked, led only a little when he is running, and he comes to meet it unless you steer him clearly away. A pass meant for him is easier to control than a loose ball.
- **Defenders:** they read a pass a beat after it is struck (sooner on harder levels and for players with the Anticipate playstyle).
- **The ball and bodies:** a loose ball that nobody takes comes off shins and bodies instead of passing through players.

Playing roles and playstyles. Every player has a playing role, which decides how he moves off the ball:
- **Forwards:** poacher, target forward, false nine.
- **Wide players:** inside forward, wide runner.
- **Midfielders:** playmaker, box-to-box, anchor.
- **Defenders:** stopper, ball-playing defender, overlapping or holding full-back.
- **Keepers:** sweeper or line keeper.

Players also have two to four playstyles, signature abilities that change how their actions come off. The best players have elite (+) versions. The playstyles are:
- **Shooting:** Curler, Rocket and Poacher's Instinct.
- **Dribbling:** Trickster, Burst, Velvet Touch and Press Proof.
- **Passing:** Maestro, Pinger and Whipped Delivery.
- **Defending:** Reader, Clean Slide, Interceptor and Bruiser.
- **Fitness and aerial:** Engine and Aerial Threat.
- **Keeping:** Cat Reflexes and Commands the Box.

A playstyle that makes the difference flashes over the player's head, and the controlled player's card shows his role and playstyles.

Feel:
- **Movement:** players accelerate according to pace and agility. They carry momentum, so at speed they bend runs gradually and have to plant and brake to turn back. They tire over the match.
- **Dribbling:** close control tightens with skill, a change of direction gets an immediate touch, and a sprinting player can knock the ball too far. A carrier with a challenger close keeps the ball on the far side of his body.
- **First touch:** it depends on the ball's pace and height, the pressure on the player and his touch. A touch can be clean and directional, heavy, or bounce off him.
- **Passing and shooting:** accuracy depends on body shape, the weaker foot, first-time strikes, pressure and sprinting. Passes lead runners by the ball's travel time, crosses curl, and driven shots move in the air.
- **Defending:** players fight shoulder-to-shoulder duels for the ball, and tackles reward timing when the ball is away from the carrier's feet.
- **Ball:** bounces lose energy according to how hard the ball lands, and spin affects how it comes off the turf.

Matches have:
- live commentary lines
- automatic substitutions for tired legs (five per side), with sides chasing a game going direct late on
- player match ratings and a player of the match

Players: 22 realistic footballers built as MetaHumans, with 16 outfield looks and 2 keepers. The looks mix faces, skin tones, hair and facial hair, and are shared out across both sides. Each wears a match kit in the club colours:
- Club shirts are striped, hooped, halved, sashed or plain; change kits are plain.
- The shirts have the look of polyester mesh, a ribbed collar and cuffs, and side piping on plain shirts.
- The shirts are cut like fitted match jerseys, close over the chest, back and sleeves, with the hem left loose over the shorts.
- Each club has its own invented crest and chest sponsor, and every shirt carries a kit-maker mark and league patches on both sleeves.
- Each player's surname and number are on the back, with the number again on the shorts. Print colours are picked to contrast with the shirt.
- Shorts have side stripes, and socks carry two stripes. Every player has boots, and the keepers wear gloves. The players are animated by the same mannequin skeleton that runs the locomotion, kicks and dives.

Controllers: any Xbox pad (XInput) and PlayStation DualShock 4 / DualSense / DualSense Edge pads (through Unreal's GameInput plugin) work, and every connected pad controls the player, whichever slot it lands in.

| Path | What it is |
|---|---|
| `Plugins/FootieGame/` | The game, as a C++ runtime plugin: match engine, ball, footballer character, game mode, player controller and HUD. |
| `Mocap/` | 13 CMU motion-capture clips converted to FBX (meters, 30 fps): `CMU_Skeleton.fbx` (reference skeleton and proxy mesh), plus Idle, Walk, Jog, Run, Sprint, six kicks and a header jump. |
| `Tools/bvh_to_fbx.py` | The Blender (bpy) script that produced `Mocap/`. |
| `Tools/make_sounds.py` | Synthesizes the stadium sounds as WAV files (standard-library Python, no recordings). |
| `Tools/fix_retargeted_pelvis.py` | Editor Python script that repairs the pelvis track of the retargeted clips (see below). |
| `Tools/make_gk_dive.py` | Editor Python script: authors `A_GK_Dive` (arms overhead) from the mannequin idle. |
| `Tools/make_net_material.py` | Editor Python script: makes `M_Net`, the masked, two-sided goal-net material. |
| `Config/FootieControllers.ini` | Append to your project's `Config/DefaultInput.ini` for PlayStation pads and single-player pad routing. |
| `Tools/bake_crowd.py` | Editor Python script: bakes posed mannequins into the crowd meshes and makes the crowd materials. |
| `Tools/make_metahuman_squad.py`, `Tools/footie_squad.json` | Editor Python script and its squad list: builds the footballer MetaHumans (preset face, hair, facial hair, shirt and shorts) into `/Game/Footie/MetaHumans`. |
| `Tools/make_kit_overlay.py` | Editor Python script: makes `M_KitOverlay`, which paints the jersey (pattern, collar, cuffs, crest, sponsor, name, number, patches), socks, boots and keeper gloves on the MetaHumans. |
| `Tools/make_kit_textures.ps1`, `Kits/` | Draws the kit graphics (number and name lettering, invented crests and sponsors, polyester mesh normal map). `Kits/` holds its output. |
| `Tools/import_kit_textures.py` | Editor Python script: imports `Kits/*.png` into `/Game/Footie/Kits` with the right compression. |
| `Tools/fit_outfits.py` | Editor Python script: tightens each built MetaHuman's shirt and shorts toward its body (a fitted jersey cut). Backs the outfits up to `/Game/_Backup/Outfits` first. |
| `Tools/make_pitch_assets.py` | Editor Python script: makes the living-pitch materials (`M_Pitch`, `M_PitchShell`, `M_GrassBit`) and render targets, the big-screen material, and imports `SM_BigScreen`. |
| `Tools/make_ball_and_boots.py` | Editor Python script: imports the ball (`/Game/Footie/Ball`) with its materials and contact shadow, and builds each MetaHuman's skinned boots (`SKM_<name>_Boots`, material `M_Boot`). |
| `Blender/make_ball.py`, `Blender/SM_Ball.fbx` | Blender script that models the 32-panel ball, and its exported FBX. |
| `Blender/make_bigscreen.py`, `Blender/SM_BigScreen.fbx` | Blender script that models the stadium big screen (LED housing, sun hood, lattice legs, walkway), and its exported FBX. |
| `Plugins/FootieGame/Source/FootieGameEditor` | Editor module with `FootieCrowdBaker.BakePosedMesh` (skeletal mesh + animation frame -> Nanite static mesh). |

## Setup
1. **Content.** In your project (FOOTie): Add Feature or Content Pack, then Third Person. This provides the `SKM_Manny` and `SKM_Quinn` mannequins and their Anim Blueprint, which the plugin uses by default.
2. **Plugin.** Copy `Plugins/FootieGame` into `FOOTie/Plugins/`. A Blueprint-only project first needs a C++ class (Tools, then New C++ Class, then any class) so Unreal generates the Visual Studio solution. Then build from Visual Studio, or reopen the editor and accept the rebuild. You need Visual Studio 2022 with the "Game development with C++" workload.
3. **Level.** Open your level with the landscape bowl. In World Settings, set GameMode Override to `FootieGameMode`.
4. **Pitch.** Place a `FootieMatch` actor (Place Actors panel, search "Footie") on the floor of the bowl. On Play it traces the ground and builds a 105 × 68 m pitch with lines and goals at the highest ground point under it. It then spawns 22 players and a broadcast camera. If you skip this step, the game mode spawns the match at the first PlayerStart.
5. **Sounds.** Run `python Tools/make_sounds.py <FOOTie>/Audio` and import the WAVs into `/Game/Footie/Audio` (tick Looping on `S_Crowd`). The match actor loads them from there by default; the game is silent without them.
6. **Crowd.** With the Third Person content and the retargeted mocap in place, run `Tools/bake_crowd.py` in the editor (Tools, Execute Python Script). It writes `/Game/Footie/Crowd` (four idle poses, a cheer pose, two materials), which the match actor uses by default. Without it the crowd is drawn as simple blocks.
7. **Dive, nets, controllers.** Run `Tools/make_gk_dive.py` and `Tools/make_net_material.py` in the editor. Enable the GameInput and GameInputWindows plugins (Edit, Plugins) and append `Config/FootieControllers.ini` to `Config/DefaultInput.ini`. The plugin itself enables ProceduralMeshComponent for the nets.
8. **Footballers.** Optional, but this is what makes the players look real. Enable the MetaHuman Character plugin (Edit, Plugins) and install the engine's "MetaHuman Creator core data" component (Epic Games Launcher, the engine's Options). Sign in to Epic in the editor, because auto-rigging and textures run in the cloud. Then:
   - Run `Tools/import_kit_textures.py`, then `Tools/make_kit_overlay.py`. To redraw the graphics, run `Tools/make_kit_textures.ps1` first. The surnames there must match the list in `FootieTeams.cpp`.
   - Run `Tools/make_metahuman_squad.py` (Tools, Execute Python Script).
   - It builds the looks listed in `footie_squad.json` into `/Game/Footie/MetaHumans/Players` and `/Keepers`. It takes about 4 minutes per look.
   - It skips looks that are already built. On a 16 GB machine, restart the editor every few looks.
   - Run `Tools/fit_outfits.py` to give the built shirts a fitted cut (about 20 s per look). It reads `fit_args.json` next to it, a list such as `{"chars": ["Players/MHC_Cameron", "Keepers/MHC_Victor"]}`. Each look's MetaHuman source must still be in `/Game/Footie/MetaHumans/Source`, because the built body has the skin under the shirt removed and the full body comes from the source. Add `"restore": true` to put the original loose outfits back.
   - Run `Tools/make_ball_and_boots.py` for the match ball and the boots (after the looks are built).
   - Add `r.GPUSkin.UnlimitedBoneInfluences=True` and `r.GPUSkin.Support16BitBoneIndex=True` under `[/Script/Engine.RendererSettings]` in `Config/DefaultEngine.ini`.

   Without these, players use the Third Person mannequins.
9. **Pitch and big screens.** Run `Tools/make_pitch_assets.py` in the editor. To change the screen model, edit `Blender/make_bigscreen.py`, run `blender --background --factory-startup --python Blender/make_bigscreen.py`, then run the script again. Without these assets the pitch falls back to plain coloured stripes and line boxes, and there are no big screens. Turn the screens off with the actor's `bBigScreens`.
10. **Defaults.** Optional: in Project Settings, Maps & Modes, set the Editor Startup Map and Game Default Map to the stadium level and the Default GameMode to `FootieGameMode`. For packaged builds, add `/Game/Mocap/Mannequin`, `/Game/Footie/Audio`, `/Game/Footie/Crowd`, `/Game/Footie/Stadium`, `/Game/Footie/Kits` and `/Game/Footie/MetaHumans` to "Additional Asset Directories to Cook", because the match actor finds those assets by path.
11. **Play.** Press Play. The setup screen comes up first (skipped when the actor's `bAutoplay` is set, or turn off `bShowMenu`).

| Keyboard | Gamepad | Action |
|---|---|---|
| WASD / arrows | Left stick | Move (relative to the camera) |
| Shift | RT | Sprint |
| J / Space (tap or hold) | A | Pass: tap = assisted to feet, hold = driven and longer. Defending: standing tackle |
| K (hold) | B | Shoot (hold for power). Defending: slide tackle |
| L | Y | Through ball. Defending: hold to call a teammate to press |
| I (hold) | X | Lob or cross |
| hold I, tap K | hold X, tap B | Chip shot |
| R | flick right stick back | Drag-back |
| F (+ direction) | flick right stick left / right | Body feint |
| double-tap Shift | flick right stick forward | Knock-on (push the ball ahead and sprint) |
| G | L3 | Fake shot |

PlayStation pads use the same layout: A = Cross, B = Circle, X = Square, Y = Triangle, LB / RB = L1 / R1, LT / RT = L2 / R2, Back / Start = Share (or Create) / Options.
| E + K | RB + B | Finesse shot |
| E | LT | Jockey |
| Q | LB | Switch player |
| C | Back | Camera: broadcast, tele, behind the player |
| Esc / P | Start | Pause (resume, restart match, quit to menu) |
| Arrows / WASD, Enter / Space | D-pad or stick, A | Menus: move, change, confirm |

In the editor, Esc stops Play, so use P to pause.

## Making the players look real
The `FootieMatch` actor's details panel has a **Footie | Characters** section:

- **PlayerAppearanceFolder / KeeperAppearanceFolder:** folders of character Blueprints, by default `/Game/Footie/MetaHumans/Players` and `/Keepers`, which is where `make_metahuman_squad.py` builds to.
  - Every `BP_*` in them is one look, and looks are dealt out so that teammates differ.
  - The look is spawned on top of the hidden mannequin, and its body, face, groom and outfit meshes all follow the mannequin's pose by bone name. Animation therefore needs no MetaHuman retargeting.
  - The outfit's materials take the shirt and shorts colours.
  - The `M_KitOverlay` overlay paints the shirt pattern, the socks with their stripes, the boots, and the keepers' gloves. It works from bind-pose position, scaled to each body's height.
  - On the outfit, the overlay places the collar, cuffs, crest, sponsor, back name and number, sleeve patches and shorts details by position. The positions were measured on the MetaHuman default garment. The shirt material is switched to a mesh-knit normal with less fuzz and more sheen.
  - The overlay also covers skin under the kit in the kit colours, so a thigh or shoulder poking through the cloth still reads as cloth.
  - Leave the folders empty to use the meshes below.
- **PlayerMeshes:** any humanoid skeletal meshes on the UE5 skeleton, such as MetaHumans (exported bodies) or kit models. Players cycle through the list. Each player's materials get the shirt colour through the first parameter found among `Tint`, `Paint Tint`, `BaseColor`, `Base Color`, `Color` and `ShirtColor`, so add one of those to your kit material.
- **Graphics** (setup menu): Performance, Balanced, High or Ultra; see Packaging and performance.
- **bMotionMatching:** use the Game Animation Sample's motion matching (see below). This is on by default and falls back to PlayerAnimClass when its assets are missing.
- **PlayerAnimClass:** the locomotion Anim Blueprint. It needs a `DefaultSlot` slot node (the Third Person one has it) so that kicks can play.
- **Kick animations** (KickPass, KickShot, KickPower, KickCross, KickThrough, KickClear) and **HeaderAnim**: retarget them from `Mocap/` as described below. They default to `/Game/Mocap/Mannequin/A_Kick_*` and `A_Jump_Header`. **KickContactTime** is the moment, in seconds into each clip, when the foot meets the ball (0.8 s; the retargeted kicks are about 1.6 s long). **HeaderContactTime** is the top of the header jump (1.8 s).

Without kick animations the game still plays, but players strike the ball with no leg motion.

## The stadium and its crowd
**bBuildStadium** (on by default) has `AFootieStadium` build a full ground round the pitch when play starts. Everything is in pitch space, so it fits any pitch size.

**What it builds:**
- A bowl that follows a rounded rectangle 9 m outside the lines.
- A 24-row lower tier with seats in every row and an aisle every 11 m, plus a walkway and glazed boxes behind it.
- An upper tier on the far side and both ends:
  - an LED ribbon on its balcony, which chases the team colours and pulses the scorer's colour after a goal;
  - the facade behind it;
  - a cantilevered roof on trusses, with a light strip along its front edge.
- On the camera side, a single-tier main stand with the TV gantry and a high roof. The broadcast camera works above it, so nothing blocks its view.
- The players' tunnel and both dugouts.
- The two big screens, standing on the lower tier in the far corners.

The ground's own floodlight towers are left out because the roofs light it. The west end is the away section, with seats in the away colour.

**Assets:** run `Tools/make_stadium_assets.py` once. It makes the concrete, cladding, roof, glass, LED and light materials, and `SM_Seat` (whose colour is set per instance).

**Crowd:** about 20 000 fans fill the seats, thinning towards the back rows, and every one is animated.
1. Enable the **AnimToTexture** plugin (FootieGame depends on it).
2. Run `Tools/make_crowd_anims.py`. It authors five clips on the mannequin, on top of the Third Person idle: clap, cheer (arms up and jumping), despair (hands on head), chant (both arms pumping) and boo.
3. The same script bakes those five clips and the two idles into bone textures. They play on a 1 400-triangle static copy of `SKM_Manny_Simple`, through `MF_BoneAnimation`.
4. Each fan's custom data picks their clip, speed and time offset, and their shirt, trouser and skin colours.

**Who supports whom:** about 74% of fans support the home team and the west end is about 88% away supporters. Shirts are the team's shirt or shorts colour.

**Reactions:**
- **Goal:** the scorer's fans cheer and jump, the other side holds their heads, and neutrals applaud.
- **Near miss, woodwork or save:** the attacking side's fans go "ooh".
- **Foul:** the fouled team's fans boo.
- **Otherwise:** fans idle, applaud more as the game gets tense, and chant in step at its tensest.

Without these assets the stadium still builds, and the posed-mannequin crowd fills its seats instead.

## Left-footed kicks and boots
- `Tools/mirror_kicks.py` bakes `<clip>_L` for every kick. It mirrors each frame across the body's left-right plane in component space, swaps the left and right bones, and applies a per-bone correction from the reference pose.
- A kick uses the player's stronger foot unless the ball goes well off to one side; this is the same rule as the weak-foot penalty. The left clip plays, and the ball is set on the left foot's line.
- `make_ball_and_boots.py` makes each boot a closed shoe with no toes and a flat sole:
  1. Take the convex hull of each foot.
  2. Remesh and smooth it.
  3. Offset it so it clears the foot.
  4. Transfer the foot's bone weights back onto it, so the boot still bends at the ball of the foot.

## Motion-matched movement (Game Animation Sample)
Running, turning, stopping, jockeying and idling come from Epic's free **Game Animation Sample** (Fab), driven by motion matching. Kicks, headers, tackles, dives and celebrations still play over it.

1. Create the sample project from Fab (Epic Games Launcher > Develop > Fab > Game Animation Sample > Create project), next to FOOTie.
2. Copy the sample's `[/Script/Engine.DataDrivenConsoleVariableSettings]` section from its `Config/DefaultEngine.ini` into FOOTie's (keep `DDCVar.ThreadSafeAnimationUpdate.Enable` off). Without it, every character logs "Failed to find console variable" every frame. That flood cost about 2.4 ms a frame in development builds and stalled the exit for over a minute while the log caught up.
3. Copy these folders from its `Content` into FOOTie's `Content`, keeping the same paths, with nothing renamed: `Blueprints`, `Audio`, `Input`, `Misc`, `Characters/UEFN_Mannequin` and `Characters/UE5_Mannequins`. That is about 3 GB.
4. Enable the sample's plugins in `FOOTie.uproject`: PoseSearch, Chooser, AnimationWarping, MotionWarping, AnimationLocomotionLibrary, AnimationLayering, CurveExpression, Mover, NetworkPrediction, ChaosMover, MoverExamples, MovieSceneAnimMixer, DrawDebugLibrary, SmartObjects, Locomotor, GameplayInteractions, RigLogic, LiveLink, LiveLinkControlRig and HairStrands.
5. Run `Tools/setup_motion_matching.py`. It lets the Manny kick clips play on the sample's mannequin.
6. In `/Game/Blueprints/SandboxCharacter_CMC_ABP`, replace the function `Update_PropertiesFromCharacter` with `Tools/motion_matching_props.dsl`. This is the unreal-mcp `BlueprintTools.write_graph_dsl` format; by hand, rebuild the same graph. The function reads the footballer through `UFootieAnimLib`: his CharacterMovement, gait (walk, run or sprint) and whether he faces his run or strafes (jockeying, receiving). It does not read the sample character's interface. Edit the sample's Blueprint itself, not a copy, because the sample's chooser tables only accept that class.
7. The first Play builds the pose-search databases, which takes a minute or two.

How it works:
- Each footballer's character mesh becomes the sample's UEFN mannequin, running the sample's CMC motion-matching graph.
- A hidden Manny attached to it runs `ABP_GenericRetarget`, tagged `RTG_UEFN_to_UE5_Mannequin`. That retargets the pose live onto the UE5 skeleton.
- The MetaHuman and boots follow that Manny, so bodies and kit fit exactly as before.
- Use the project's own `SKM_Manny_Simple` as that Manny. The sample's copy has different bones, and the MetaHuman's arms twist.
- If the sample's assets are missing, or **bMotionMatching** is off on the match actor, the old `PlayerAnimClass` graph is used.

## Kick contact and keeper clips
The motion-matching graph's leg IK pulls each foot to its `ik_foot_l` / `ik_foot_r` bone. Retargeted mocap never keyed those bones, so they stayed at the reference pose and the kicking foot was glued to the turf mid-strike. `Tools/fix_ik_bones.py` keys the IK foot and hand bones onto the real limbs, every frame, in every clip in `/Game/Mocap/Mannequin`. Run it again after adding or re-authoring a clip there.

- **Kicks:** the kick clips' contact frame (0.833 s) and the spot where the boot meets the ball were measured from the clips. During the wind-up, the ball is set on that spot. The clip plays from the start of its backswing, with its tempo fitted so the contact frame lands on the hit. With `-LogCmds="LogTemp Verbose"`, every kick logs how close the boot came. On a CPU match, kicks of a held ball average about 0.15-0.2 m from the ball's centre, about one ball radius.
- **Dribbling:** a touch is made by a boot. When one is due, the carrier waits up to a stride for a foot to swing through the ball, and the ball leaves from that foot.
- **Keepers:** `Tools/make_gk_anims.py` authors `A_GK_Set`, `A_GK_DiveHigh`, `A_GK_DiveLow`, `A_GK_CatchChest`, `A_GK_CatchHigh` and `A_GK_Scoop` on the mannequin over the idle, posed with two-bone IK. Run `fix_ik_bones.py` after it.

## Retargeting the mocap
1. Import `Mocap/CMU_Skeleton.fbx` as a Skeletal Mesh. This creates the CMU skeleton.
2. Import the `A_*.fbx` files as animations onto that skeleton (skip importing their meshes).
3. Create an IK Rig for the CMU skeleton, with chains for spine, head, arms and legs, and the hips as the retarget root. Use the IK Retargeter, with the UE5 mannequin's own IK Rig as the target, to export the clips onto SKM_Manny or a MetaHuman.
4. **Fix the pelvis.** The CMU FBX translation tracks are in metres while the retargeter treats the source as centimetres, so the retargeted pelvis lands about 96 m up and a metre off to the side, and the body vanishes from the screen while a kick plays. Run `Tools/fix_retargeted_pelvis.py` in the editor (Tools, Execute Python Script). It rescales the pelvis to the mannequin's height and anchors it at the contact frame. Rotations are untouched.
5. Put the clips in `/Game/Mocap/Mannequin` (the actor's defaults) or assign them to the match actor's slots.

## Packaging and performance
**Graphics** in the setup menu has four levels: Performance, Balanced, High and Ultra. They map to the engine's overall scalability levels 0–3. The choice is saved in GameUserSettings; a first run uses High.

**Packaging config:** besides the cook folders already in `DefaultGame.ini` (Mocap, Audio, Mannequins, Crowd, Stadium, Kits, MetaHumans), packaging needs:
- `+DirectoriesToAlwaysCook=(Path="/Game/Footie/Ball")` and `(Path="/Game/Footie/Cook")`.
- `/Game/Footie/Cook/PAL_RuntimeLoaded`, made by `Tools/make_cook_label.py`. This always-cooked label lists what the game loads by path at runtime: the motion-matching graph, the retarget graph and the sample's mannequins. The cooker follows them to every chooser, pose database and clip.
- An asset-manager entry for GameFeatureData, which one of the Game Animation Sample's plugins requires:
  `[/Script/Engine.AssetManagerSettings]`
  `+PrimaryAssetTypesToScan=(PrimaryAssetType="GameFeatureData",AssetBaseClass="/Script/GameFeatures.GameFeatureData",bHasBlueprintClasses=False,bIsEditorOnly=False,Directories=((Path="/Game/Unused")),SpecificAssets=,Rules=(Priority=-1,ChunkId=-1,bApplyRecursively=True,CookRule=AlwaysCook))`
- Stage outside OneDrive. OneDrive locks the staging folder.

**Packaging and benchmarking:** `Tools/package_and_bench.ps1` packages the game (Shipping by default, about 2.9 GB). It then runs the built-in benchmark at every graphics level. The benchmark itself works on any build:
- `FOOTie.exe -FootieBench=45 -FootieQuality=3` plays a CPU-vs-CPU match.
- After a 10-second warm-up it times frames, the game thread, the render thread and the GPU.
- It writes `footie_bench.txt` to the Saved folder (`%LOCALAPPDATA%\FOOTie\Saved` for Shipping) and quits.
- `-FootieWatch` alone just starts a CPU-vs-CPU match.

Shipping, 1080p window, 22 MetaHuman players, about 20 000 animated fans:

| Graphics | Average | 1% low |
|---|---|---|
| Ultra | 64 fps | 46 fps |
| High | 94 fps | 67 fps |
| Balanced | 101 fps | 75 fps |
| Performance | 162 fps | 102 fps |

What made the difference (Ultra went from 24 to 64 fps):
- **Crowd updates:** fan reactions update only the changed instances (`MarkRenderInstancesDirty`), instead of rebuilding the crowd's render state every frame. This saved about 20 ms of render thread.
- **Hidden meshes:** the hidden animation drivers (the sample mannequin and the Manny) are invisible components, not just undrawn ones.
- **Player parts:**
  - Every skinned part (body, outfit, boots) and every groom is left out of the ray-tracing scene.
  - Physics-body sync with the animation is off, and bounds are fixed.
  - Hair, beards and eyebrows draw their rigid-mesh level of detail during play, and full strands in replays.
- **Fans and seats:** they stay out of global illumination, distance fields, ray tracing and decals.

## How it works
- `FootieMatch` runs everything in "pitch space": meters, with the origin at the centre spot. It steps at a fixed 120 Hz and converts to world space only for rendering. Footballers are regular `ACharacter`s with CharacterMovement, steered by the match.
- `FootieBall` integrates gravity, quadratic drag, Magnus swerve, bounces, rolling friction, posts, crossbar and net. Its trajectory solvers aim shots and lofted passes.
- The AI (team shape, support, runs, pressing, marking, carrier decisions, goalkeeping) and the rules (throw-ins, corners, goal kicks, fouls, penalties, offside, halves with stoppage time) are ported from `../soccer/src/ai.js` and `match.js`.
- Settings on the actor: Home and Away teams (left empty, they come from the club catalogue via HomeClub / AwayClub), match length, difficulty, CPU-vs-CPU autoplay, setup menu on/off, and grass colours.
- **Footie | Audio**: every sound slot, plus Volume. **Footie | Stadium**: dressing and floodlight towers on/off, real floodlight lamps (off by day); the crowd meshes and materials; the crowd's spacing, cap and the height band above the pitch where spectators are seated (they only go on slopes that face the pitch). **Footie | Replay**: goal replays on/off, length and slow-motion speed.
- Fair play:
  - **Offside:** it applies to headers, flick-ons, and an offside player deflecting the ball. It never applies from a throw-in.
  - **Keepers:** a keeper may not handle a deliberate pass or throw-in from a teammate. A keeper holding the ball can't be challenged.
  - **Throw-ins:** a throw-in can't score directly; it's a goal kick, or a corner if it goes into the thrower's own net.
  - **Stoppage time:** stalling over your own restart is added on. An attack near goal can delay the whistle by no more than 1.5 minutes.
  - **Tricks:** a repeated feint or fake shot within four seconds rarely fools anyone. Knock-ons are capped at sprint speed and cost stamina.
  - **Leaving a match:** a league or cup match you leave counts as a 3-0 defeat, or the real score if that was worse. This covers quitting, restarting and closing the game.
- Replays record every player's position, facing and velocity, the ball, and every kick or header clip at 30 Hz. Playback drives the characters through their own movement at a slowed global time dilation, so their locomotion and kick animations play in slow motion too.

Motion data: CMU Graphics Lab Motion Capture Database (mocap.cs.cmu.edu), created with funding from NSF EIA-0196217.
