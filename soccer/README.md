# Touchline 26

An 11-a-side 3D football game that runs in the browser, in the style of the console football games of the mid-2010s. It has a broadcast camera, players animated from real motion capture, a full ruleset, replays and match stats. All clubs, players and sponsors are fictional.

## Play

```bash
cd soccer
python3 -m http.server 8080      # any static server works
# open http://localhost:8080
```

Opening `index.html` straight from disk won't work, because browsers block ES modules and `fetch` from `file://` URLs.

| Keyboard | Gamepad | Action |
|---|---|---|
| WASD / arrows | Left stick | Move |
| Shift | RT | Sprint |
| J / Space | A | Short pass. Defending: tackle, hold to contain |
| K (hold) | B | Shoot (hold for power). Defending: slide tackle |
| L | Y | Through ball. Defending: hold for a teammate to press |
| I (hold) | X | Lob or cross (hold for distance) |
| E + K | RB + B | Finesse shot (curls toward the far post) |
| E | LT | Jockey (defensive shuffle) |
| Q | LB | Switch player |
| C | Back | Cycle camera (broadcast, tele, pro) |
| Esc / P | Start | Pause |

Touch devices get an on-screen stick and buttons.

## What's in it

- **Motion capture.** Player movement comes from the CMU Graphics Lab Motion Capture Database:
  - Locomotion blends idle, walk, run, jog and sprint, phase-synced on the left heel strike.
  - Kicks fire on the exact contact frame of the recorded kick, mirrored for left-footed strikes.
  - Slide tackles, falls, keeper dives, catches and celebrations add procedural layers on top.
  - Players lean into turns and track the ball with their heads.
- **Player bodies.** These are generated procedurally around the mocap skeleton and smoothly skinned. Kit patterns (stripes, hoops, halves, sash) are drawn per pixel, and every player has a shirt number.
- **Ball physics.** Gravity, quadratic air drag, Magnus swerve from spin, bounces, rolling friction, posts, crossbar and rippling nets. A trajectory solver aims shots and lofted passes.
- **AI:**
  - The team shape moves with the ball, and attackers respect the offside line.
  - Players offer support angles and make runs in behind; defenders press, cover and mark goal-side.
  - Ball carriers weigh shooting, short passes, through balls, long balls, crosses and dribbling into space.
  - Keepers position on the angle, read shots, and dive, catch or parry.
- **Rules.** Kick-offs, goals (whole ball over the line), throw-ins, corners, goal kicks, fouls, free kicks with walls, penalties, offside, two halves with stoppage time, and full-time stats.
- **Presentation:**
  - A floodlit two-tier stadium (or a day match) with an animated crowd that reacts to the play, and scrolling LED ad boards.
  - A scorebug, radar, controlled-player indicator, power bar, goal banner, scorer lower-third, and a slow-motion replay of every goal.
  - Synthesized crowd chants, whistle and ball sounds.

## Project layout

| Path | What it is |
|---|---|
| `index.html` | Page, menus, HUD markup and styles |
| `src/main.js` | Boot, renderer and postprocessing, menus, main loop, replays |
| `src/match.js` | Match engine: possession, dribbling, passing, shooting, tackles, saves, rules, set pieces, user control |
| `src/ai.js` | Team shape, support, runs, pressing, marking, carrier decisions, goalkeeping |
| `src/actor.js` | Footballer movement model and animation layering |
| `src/anim.js` | Mocap clip sampling, blending, mirroring |
| `src/player-model.js` | Procedural skinned player mesh and kit shader |
| `src/ball.js` | Ball physics, trajectory prediction, kick solvers |
| `src/stadium.js` | Pitch, goals and nets, stands and crowd, lights, ad boards |
| `src/camera.js`, `input.js`, `hud.js`, `audio.js`, `replay.js`, `teams.js`, `config.js` | Supporting systems |
| `tools/bvh2anim.mjs` | Converts CMU BVH files into `assets/anim.json`: cycle detection, phase alignment, kick contact detection |
| `tools/viewer.html` | Debug viewer for single clips |
| `RESOURCES.md` | Survey of the top GitHub game, physics, animation and mocap projects, and what was used |

## Rebuilding the animation pack

```bash
git clone --depth 1 --filter=blob:none --no-checkout https://github.com/una-dinosauria/cmu-mocap ../cmu-mocap
cd ../cmu-mocap && git checkout HEAD -- data/010 data/011 data/016 data/009 data/035 data/002 data/013 data/040
cd ../soccer && npm install && npm run anim
```

`npm run build` vendors three.js and copies the game into `../dist/soccer` for GitHub Pages.

## Credits

- The data used in this project was obtained from [mocap.cs.cmu.edu](http://mocap.cs.cmu.edu). The database was created with funding from NSF EIA-0196217. BVH conversion by B. Hahne.
- Rendering by [three.js](https://github.com/mrdoob/three.js) (MIT).
