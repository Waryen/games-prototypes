# 3d-engine

Reusable C++17 static library for native 3D prototypes. The only third-party dependency is raylib 6.2, fetched by CMake.

Game rules stay out of this folder. The engine draws, ticks, and answers spatial queries.

## Build

The library is built as part of the repository CMake project:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Link a game with `target_link_libraries(your_game PRIVATE engine3d)`.

## API

Include `engine/engine.hpp`.

### Math

`clampf`, `lerpf`, `wrapAngle`, `angleLerp`, `distxz`, `yawFromDir`, and small `Vector3` helpers.

### Mesh and textures

- `makeBox`, `makePlane`, `makeCylinder`, `makeMarker`
- `MeshBuilder` for custom geometry, then `mbUpload`
- Procedural textures: concrete, rust metal, crates, hazard stripes, floor tiles, grates, camo, noise

All textures use nearest-neighbor filtering.

### Scene and camera

- `Scene` / `Entity` with position, yaw/pitch/roll, scale, tint, texture
- `CameraRig::followHigh` — MGS-style high follow camera
- `CameraRig::firstPerson` — look-around camera
- `CameraRig::snapHigh` — instant cut

### Renderer

`Renderer` draws to a 320x240 target and upscales with nearest filtering.

PSX features, implemented in GLSL:

- low internal resolution
- vertex snapping
- affine (`noperspective`) texture mapping
- Gouraud / vertex lighting
- distance fog
- Bayer dithering and 15-bit color reduction
- optional CRT scanlines (`setCrt`)

Call `beginScene`, draw entities or meshes, `endScene`, then `present`. HUD is drawn after `present` at window resolution.

### Animation

`CharacterRig` builds a low-poly hierarchical humanoid (operative or guard) and plays idle, walk, run, crouch, crawl, aim, shoot, hit, death, wall-hug, look, and yawn poses.

### Collision and queries

- `resolveCapsuleAABBs` — capsule vs AABB on XZ, respecting height
- `groundHeight` — walkable platforms and catwalks
- `ceilingBlocks` — crawl-space ceilings
- `lineOfSight`, `raycastAABBs`, `inVisionCone`, `nearestWall`

### Navigation

`NavGrid::build` marks blocked cells from level AABBs. `findPath` runs A* and returns world-space waypoints.

### Audio

`Audio::init` synthesizes sound effects and looping music into raylib buffers at startup. No audio files are loaded.

Tracks: infiltration, caution, alert, evasion.

### Input

Keyboard by default. Gamepad left stick / face buttons are mapped when a pad is present. Test harnesses can inject virtual keys.

### HUD

`hudText`, `hudWrap`, `hudRect`, `hudRectLines`, `hudTextCenter`.

### Level data

`parseLevelMap` reads a simple ASCII grid. Games interpret the characters.

### Loop

`FixedLoop` consumes a frame delta in 60 Hz steps.

## Design notes

- Desktop OpenGL 3.3 via raylib.
- Collision is 3D enough for standing, crouching, crawling, and catwalks, while stealth queries stay cheap.
- The PSX look is the default. CRT is a toggle.
