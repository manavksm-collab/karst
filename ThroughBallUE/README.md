# Through Ball for Unreal Engine 5

This is an Unreal Engine 5 C++ port of the browser game in `football/through-ball.html`. It keeps the same gameplay: pass, through-ball, lob and shot gauges, the shot feint, shielding, match-up and press defending, team press, slide tackles, offside, fouls and cards, penalties, corners, throw-ins, goal kicks, posts and bar, keeper saves and parries, half time and full time with stats, and slow-motion goal replays. Unreal adds Lumen global illumination, virtual shadow maps, a physical sky and TSR.

## What's here

| Path | What it is |
| --- | --- |
| `Source/ThroughBall/Public/FootballSim.h`, `Private/FootballSim.cpp` | The whole match simulation (physics, rules, AI, replay buffer) in plain C++ with no engine types, ported line by line from the browser game |
| `Private/FootballMatch.cpp` | Runs the sim at a fixed 60 Hz. Builds the pitch, goals, stadium, crowd and 22 jointed players from engine basic shapes, animates the players procedurally and drives the broadcast, intro and replay cameras |
| `Private/FootballPlayerController.cpp` | Keyboard and gamepad input |
| `Private/FootballHUD.cpp` | Canvas HUD: score bug, clock, radar, toasts, goal banner, the controlled player's name, stamina and gauge, plus the menu, pause and stats screens |
| `Private/FootballGameMode.cpp` | Spawns the match |
| `Tools/SimSoak.cpp` | A headless soak test for the sim, built with a normal compiler |

The project ships no `.uasset` or `.umap` files. It opens the engine's empty `Entry` map, and the game mode builds everything at runtime. You can clone it and press Play without importing anything.

## Build and run

You need **Unreal Engine 5.8** (5.4 or later should also work) and a C++ toolchain: Visual Studio 2022 with the "Game development with C++" workload on Windows, Xcode on macOS, or the engine's bundled clang on Linux.

1. Right-click `ThroughBall.uproject` and choose **Generate Visual Studio project files**. On a different engine version, choose **Switch Unreal Engine version** first.
2. Open `ThroughBall.sln`, set the configuration to **Development Editor**, and build. Alternatively, double-click the `.uproject` and let it build the module when prompted.
3. In the editor, press **Play**. A demo match plays behind the menu; press **Enter** (or **A**) to kick off.

Command-line build on Windows:

```bash
"C:/Program Files/Epic Games/UE_5.8/Engine/Build/BatchFiles/Build.bat" ThroughBallEditor Win64 Development -Project="%CD%/ThroughBall.uproject" -WaitMutex
```

To package, use **Platforms → Windows → Package Project** in the editor.

## Controls

| | Keyboard | Gamepad |
| --- | --- | --- |
| Move | WASD / arrows | Left stick / D-pad |
| Sprint | Shift | RB |
| Pass (hold for power) | J | A |
| Through ball | L | Y |
| Lob / cross | I | B |
| Shoot (hold for power) | K | X |
| Shot feint | Tap J while the shot gauge fills | Tap A while charging |
| Shield | E | RT / LT |
| Defend: match-up | Hold J | Hold A |
| Defend: press | Hold K | Hold X |
| Defend: team press | Hold L | Hold Y |
| Slide tackle | I | B |
| Switch player | Space / Q | LB |
| Camera (Wide, Broadcast, Close) | C | View |
| Pause | P / Esc | Start |
| Menu | Left/Right difficulty, Up/Down length, Enter to start | D-pad, A |

## Testing the simulation without Unreal

```bash
g++ -std=c++17 -O2 -I Source/ThroughBall/Public Tools/SimSoak.cpp Source/ThroughBall/Private/FootballSim.cpp -o simsoak
```

```bash
./simsoak 12 1000
```

The first argument is the number of matches and the second is the seed. Odd-numbered matches are driven by random "human" input. The test fails on NaN, on players or the ball leaving the world, or on a set piece that is never taken.

## Sound

The match makes no sound until you give it sounds. Make a Blueprint subclass of `FootballMatch` and set **Kick Sound**, **Whistle Sound**, **Roar Sound** and **Crowd Loop** (set the crowd loop asset to loop). Then point `FootballGameMode`'s **Match Class** at the Blueprint, for example in a Blueprint subclass of the game mode set in Project Settings. The same events are also exposed as the `OnKick`, `OnWhistle` and `OnRoar` delegates.

## Getting closer to a console football look

The gameplay is complete. The players, though, are jointed primitive figures, and most of the remaining visual gap is in characters and animation:

1. **Characters**: replace the figures with skeletal meshes, such as MetaHumans or a marketplace footballer pack. `AFootballMatch::AnimateFigure` is the single place that poses a player from the sim's state (`x, y, face, speed, phase, slideT, diveDir, kickAnim, jump, celebrate`). Swap it for a skeletal mesh component plus an Animation Blueprint that reads those values.
2. **Animation**: Epic's free **Game Animation Sample** project has motion matching set up for locomotion. Feed it each player's velocity and facing from the sim, and add montages for kicks, tackles, dives and headers, timed from `kickAnim`, `slideT` and the keeper's `dive`.
3. **Stadium**: replace `BuildStadium` with a modelled stadium (Fab has several). Keep the pitch dimensions: one sim metre is 100 Unreal units, with the centre spot at the world origin and +X toward the right-hand goal.
4. **Pitch**: give the grass a material with real texture and a normal map, plus some grass blades via a landscape grass type or Nanite foliage.

## Status

- The match simulation compiles with g++ and clang with no shadowing warnings. It passed the soak test over 300 seeded matches, both AI against AI and against random human input.
- The Unreal-side code (match actor, HUD, controller and game mode) **has not been compiled against a real engine yet**, because none was available where it was written. It was checked against a stub of the engine API only. If the first build reports errors, they are most likely small API mismatches for your engine version; paste the errors back and they can be fixed quickly.
