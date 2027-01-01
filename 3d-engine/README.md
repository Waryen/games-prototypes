# 3d-engine

A tiny reusable browser 3D engine for game prototypes. Plain ES modules, raw WebGL2, zero runtime dependencies.

## What it provides

- **Renderer**: WebGL2 scene pass with directional light, fog, optional PSX-style low-res framebuffer, vertex snapping, and dithering.
- **Math**: `Vec3`, `Mat4`, angle helpers.
- **Meshes**: boxes, planes, cylinders, low-poly humanoids, simple markers.
- **Scene**: entities with parent/child transforms.
- **Camera**: perspective camera with a top-down follow helper.
- **Input**: keyboard state, pressed edges, WASD/arrow axis.
- **Loop**: fixed-timestep game loop.
- **Collision**: circle vs AABB resolution, 2D segment tests, line of sight, vision cones.
- **Audio**: WebAudio synth helpers (tones, noise, footsteps, gunshots, drones).
- **HUD**: 2D overlay canvas helpers.
- **Textures**: canvas-generated noise and grid textures uploaded as nearest-neighbor WebGL textures.

## Usage

Serve the repository over HTTP (ES modules will not load from `file://`):

```bash
node server.js
```

Then import from a game:

```js
import {
  createEngine,
  Entity,
  createBox,
  createHumanoid,
} from "../../3d-engine/src/index.js";

const engine = createEngine({
  canvas: document.getElementById("view"),
  hudCanvas: document.getElementById("hud"),
  psx: true,
  internalWidth: 640,
  internalHeight: 360,
});

const floor = engine.scene.add(new Entity({
  mesh: createBox(20, 0.2, 20, [0.3, 0.32, 0.3]),
  position: [0, -0.1, 0],
}));

engine.start({
  update(dt) {
    engine.camera.followTopDown([0, 0, 0], dt);
  },
  render() {
    engine.drawScene();
    engine.overlay?.clear();
  },
});
```

## Design notes

- Game-specific rules stay out of this folder. The engine only draws, ticks, and answers spatial queries.
- The PSX look is optional (`psx: true`). The scene renders to a small framebuffer and is upscaled with nearest-neighbor filtering.
- Collision and line of sight are 2D on the XZ plane, which is enough for top-down stealth prototypes.
- Audio must be unlocked from a user gesture (`engine.audio.unlock()`), which browsers require.
