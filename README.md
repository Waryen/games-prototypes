# games-prototypes

Browser game prototypes and a tiny shared 3D engine.

## Projects

- [`3d-engine/`](3d-engine/) — reusable WebGL2 engine for prototypes
- [`games/tactical-agent/`](games/tactical-agent/) — first stealth prototype

## Run a game

```bash
node server.js
```

Then open [http://127.0.0.1:4173/games/tactical-agent/](http://127.0.0.1:4173/games/tactical-agent/).

The server is a zero-dependency Node static file host. Any other static server pointed at the repo root also works.

## Tests

End-to-end tests use Playwright and a real browser:

```bash
npm install
npx playwright install chromium
npm test
```

Tests load `games/tactical-agent/?test=1`, check that WebGL renders, and exercise movement, detection, shooting, mission complete, and game over.
