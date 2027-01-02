# games-prototypes

Native and archived game prototypes.

## Layout

- [`3d-engine/`](3d-engine/) — reusable C++17 / raylib engine with a PSX-style renderer
- [`games/tactical-agent/`](games/tactical-agent/) — native stealth game, Windows 11 x64 executable
- [`archive/js-prototype/`](archive/js-prototype/) — original browser WebGL2 prototype

## Play Tactical Agent

Download the Windows zip from the latest GitHub Release or from the `tactical-agent-windows-x64` artifact on the `build` workflow, then run `tactical-agent.exe`.

To build from source, see [`games/tactical-agent/README.md`](games/tactical-agent/README.md).

## Archived browser prototype

```bash
cd archive/js-prototype
node server.js
```

Then open http://127.0.0.1:4173/games/tactical-agent/.
