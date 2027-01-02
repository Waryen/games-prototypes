# Tactical Agent

A single-level stealth prototype inspired by late-90s top-down tactical action games. You are a spy inside a factory. Reach the south assembly bay and disarm the charge. Stay unseen if you can; the sidearm is a last resort.

The game uses the reusable engine in `../../3d-engine`. All geometry, textures, and sounds are generated in code.

## Run

This is the archived browser prototype. From `archive/js-prototype/`:

```bash
node server.js
```

Open [http://127.0.0.1:4173/games/tactical-agent/](http://127.0.0.1:4173/games/tactical-agent/).

ES modules need HTTP, so opening `index.html` from disk will not work.

## Controls

| Action | Keys |
| --- | --- |
| Move | WASD or arrow keys |
| Crouch / slow | Shift or C |
| Fire | Space or F |
| Interact / disarm | Hold E near the charge |
| Advance briefing | Enter or Space |
| Pause | P or Esc |
| Mute | M |
| Restart after win/lose | R, Enter, or Space |

## Mission

1. Read the secure-channel briefing.
2. Cross the factory using the warehouse route or the west service corridor.
3. Avoid guard vision cones. Crates and walls block sight.
4. If spotted, break line of sight and wait for the search to end. Radar is jammed during alert.
5. Hold E at the blinking charge to disarm it.

Gunshots alert nearby guards. Ammunition is limited. If your health reaches zero, or the mission timer expires, the run is lost.

## Test hook

Append `?test=1` to skip the briefing and expose `window.__game` for end-to-end tests:

- `skipBriefing()`, `setPlayer(x, z, yaw)`, `setGuard(id, x, z, yaw)`
- `teleportToBomb()`, `damage(n)`, `sample()`
- live fields: `mode`, `ammo`, `health`, `player`, `guards`, `alert`

## Design notes

- Camera is a high follow camera, close to classic tactical stealth framing.
- Rendering uses a 640x360 framebuffer, nearest-neighbor upscale, vertex snapping, and light dithering.
- Guards patrol waypoints, fill a suspicion meter, show a marker when unsure or alerted, then search before returning to patrol.
- Collision and line of sight are 2D on the factory floor, which matches the camera.
