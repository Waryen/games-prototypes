import { TacticalAgentGame } from "./game.js";

const params = new URLSearchParams(location.search);
const testMode = params.has("test");

const canvas = document.getElementById("view");
const hudCanvas = document.getElementById("hud");

const errors = [];
window.addEventListener("error", (e) => errors.push(String(e.message || e.error)));
window.__pageErrors = errors;

try {
  const game = new TacticalAgentGame({ canvas, hudCanvas, testMode });
  if (testMode) game.skipBriefing();
  game.start();
  window.__tacticalAgent = game;
} catch (err) {
  errors.push(String(err && err.stack ? err.stack : err));
  const hud = hudCanvas.getContext("2d");
  hudCanvas.width = window.innerWidth;
  hudCanvas.height = window.innerHeight;
  hud.fillStyle = "#200";
  hud.fillRect(0, 0, hudCanvas.width, hudCanvas.height);
  hud.fillStyle = "#f88";
  hud.font = "16px monospace";
  hud.fillText(String(err), 20, 40);
  throw err;
}
