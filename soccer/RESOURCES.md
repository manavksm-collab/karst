# Open-source building blocks: game engines, animation and motion capture

These are the most-starred projects found on GitHub for this game. Star and fork counts are from the GitHub search API on 3 December 2026. The **Used** column says what Touchline 26 actually depends on.

## What the game uses

| Project | Stars | Forks | License | Role in Touchline 26 |
|---|---:|---:|---|---|
| [mrdoob/three.js](https://github.com/mrdoob/three.js) | 120,181 | 37,135 | MIT | 3D renderer: skinned meshes, shadows, postprocessing (bloom), instanced crowd. Installed from npm (`three@0.170.0`) and vendored in `vendor/`. |
| [una-dinosauria/cmu-mocap](https://github.com/una-dinosauria/cmu-mocap) | 206 | 59 | CMU terms (free incl. commercial, acknowledgment requested) | Motion capture: the BVH release of the CMU Graphics Lab database. 13 clips (soccer kicks, runs, jogs, sprint, walk, idle, jump) are converted by `tools/bvh2anim.mjs`. |

Everything else (ball physics, AI, rules, player bodies, stadium, audio) is written for this project, because a football game needs specific behavior that general-purpose libraries don't provide. For example, the ball needs air drag and Magnus swerve, which rigid-body engines don't model.

## Game and rendering engines

| Project | Stars | Forks | License | Notes |
|---|---:|---:|---|---|
| [godotengine/godot](https://github.com/godotengine/godot) | 121,402 | 27,777 | MIT | Best open-source desktop engine. The natural next step for a native, console-style version. |
| [mrdoob/three.js](https://github.com/mrdoob/three.js) | 120,181 | 37,135 | MIT | **Used.** Most-starred web 3D library. |
| [bevyengine/bevy](https://github.com/bevyengine/bevy) | 50,185 | 5,135 | Apache-2.0 | Rust ECS engine. |
| [pixijs/pixijs](https://github.com/pixijs/pixijs) | 49,006 | 5,195 | MIT | 2D only. |
| [4ian/GDevelop](https://github.com/4ian/GDevelop) | 29,579 | 1,704 | custom | No-code engine. |
| [BabylonJS/Babylon.js](https://github.com/BabylonJS/Babylon.js) | 26,581 | 3,762 | Apache-2.0 | Full web game engine. A drop-in alternative to three.js. |
| [lettier/3d-game-shaders-for-beginners](https://github.com/lettier/3d-game-shaders-for-beginners) | 20,197 | 1,497 | none | Shader techniques reference (SSAO, depth of field, and more). |
| [melonjs/melonJS](https://github.com/melonjs/melonJS) | 6,543 | 685 | MIT | |
| [galacean/engine](https://github.com/galacean/engine) | 5,931 | 411 | MIT | |

## Physics

| Project | Stars | Forks | License | Notes |
|---|---:|---:|---|---|
| [liabru/matter-js](https://github.com/liabru/matter-js) | 18,723 | 2,018 | MIT | 2D. |
| [erincatto/box3d](https://github.com/erincatto/box3d) | 6,852 | 406 | MIT | 3D successor to Box2D. |
| [dimforge/rapier](https://github.com/dimforge/rapier) | 6,177 | 459 | Apache-2.0 | Fast WASM build for the web. A good fit if ragdolls or player collisions are added later. |
| [schteppe/cannon.js](https://github.com/schteppe/cannon.js) | 5,013 | 742 | MIT | |
| [kripken/ammo.js](https://github.com/kripken/ammo.js) | 4,624 | 583 | zlib | Bullet compiled to JavaScript. |

## Motion capture: recording your own animation

| Project | Stars | Forks | License | Notes |
|---|---:|---:|---|---|
| [freemocap/freemocap](https://github.com/freemocap/freemocap) | 10,963 | 1,062 | AGPL-3.0 | Multi-webcam markerless mocap. Exports animation you can convert to BVH. |
| [zju3dv/EasyMocap](https://github.com/zju3dv/EasyMocap) | 5,000 | 576 | custom | Research mocap toolkit. |
| [toyxyz/toyxyz_RGBMocap](https://github.com/toyxyz/toyxyz_RGBMocap) | 4,569 | 603 | custom | Video mocap with humanoid retargeting (Windows). |
| [facebookresearch/VideoPose3D](https://github.com/facebookresearch/VideoPose3D) | 4,067 | 789 | custom | 3D pose from video. |
| [xianfei/SysMocap](https://github.com/xianfei/SysMocap) | 3,284 | 492 | MPL-2.0 | Real-time mocap for 3D characters. |
| [jyjblrd/Low-Cost-Mocap](https://github.com/jyjblrd/Low-Cost-Mocap) | 2,705 | 478 | MIT | Hardware marker tracking. |
| [jeffffffli/HybrIK](https://github.com/jeffffffli/HybrIK) | 1,637 | 189 | MIT | Neural inverse kinematics for body pose. |
| [una-dinosauria/3d-pose-baseline](https://github.com/una-dinosauria/3d-pose-baseline) | 1,466 | 357 | MIT | |
| [FORTH-ModelBasedTracker/MocapNET](https://github.com/FORTH-ModelBasedTracker/MocapNET) | 957 | 145 | custom | Outputs BVH directly, so it plugs straight into `tools/bvh2anim.mjs`. |
| [KevinLTT/video2bvh](https://github.com/KevinLTT/video2bvh) | 657 | 101 | MIT | Video to BVH. The fastest route to new football moves (headers, dives, slides) recorded from your own footage. |

## Animation: characters and motion design

| Project | Stars | Forks | License | Notes |
|---|---:|---:|---|---|
| [HumanAIGC/AnimateAnyone](https://github.com/HumanAIGC/AnimateAnyone) | 14,782 | 1,011 | Apache-2.0 | Image-to-video. Not real-time. |
| [sebastianstarke/AI4Animation](https://github.com/sebastianstarke/AI4Animation) | 8,954 | 1,143 | none | Neural motion matching research (Unity). The technique behind modern sports-game locomotion. |
| [motiondivision/motion](https://github.com/motiondivision/motion) | 36,051 | 1,673 | MIT | UI motion for React and JavaScript menus. |
| [airbnb/lottie-web](https://github.com/airbnb/lottie-web) | 32,786 | 3,009 | MIT | Plays After Effects animations on the web. Good for menu and scoreboard intros. |
| [GraphiteEditor/Graphite](https://github.com/GraphiteEditor/Graphite) | 28,110 | 1,347 | Apache-2.0 | 2D graphics and motion design editor. |
| [mojs/mojs](https://github.com/mojs/mojs) | 18,961 | 911 | MIT | Motion graphics for the web. |
| [Mwni/blender-animation-retargeting](https://github.com/Mwni/blender-animation-retargeting) | 745 | 71 | none | Retarget mocap onto any rig in Blender. |
| [omimo/MocapJS](https://github.com/omimo/MocapJS) | 72 | 13 | MIT | BVH playback for three.js. |

## Football-specific

| Project | Stars | Forks | License | Notes |
|---|---:|---:|---|---|
| [openfootmanager/openfootmanager](https://github.com/openfootmanager/openfootmanager) | 1,207 | 211 | GPL-3.0 | Management sim, not a match engine. |
| [SoccerNet/sn-gamestate](https://github.com/SoccerNet/sn-gamestate) | 473 | 103 | GPL-3.0 | Player tracking from broadcast video. A possible data source for AI positioning. |
| [ZOXEXIVO/open-football](https://github.com/ZOXEXIVO/open-football) | 275 | 47 | Apache-2.0 | Match simulation engine in Rust. |
| [GallagherAiden/footballSimulationEngine](https://github.com/GallagherAiden/footballSimulationEngine) | 186 | 48 | MIT | Node.js match simulation. |

There is no high-quality open-source 3D football game on GitHub to build on, which is why the match engine here is written from scratch.

## Why not install everything

Most of these overlap: three.js, Babylon.js and Godot are each a complete renderer, and only one can be used. The desktop engines (Godot, Unreal, Unity) and the research mocap tools (which need Python, a GPU, camera rigs or Windows) can't be built or run in the environment where this game was made. A browser game also has to stay small enough to load quickly.

The project therefore installs the top-starred web 3D engine plus real motion-capture data, and documents the rest as the upgrade path.
