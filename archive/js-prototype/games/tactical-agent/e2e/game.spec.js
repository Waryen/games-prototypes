import { test, expect } from "@playwright/test";

async function loadGame(page) {
  const errors = [];
  page.on("pageerror", (err) => errors.push(String(err)));
  page.on("console", (msg) => {
    if (msg.type() === "error") errors.push(msg.text());
  });
  await page.goto("/games/tactical-agent/?test=1");
  await page.waitForFunction(() => window.__game && window.__game.ready);
  return errors;
}

test("page loads without console errors and WebGL canvas renders", async ({ page }) => {
  const errors = await loadGame(page);
  const canvas = page.locator("#view");
  await expect(canvas).toBeVisible();
  await page.waitForTimeout(250);
  const info = await page.evaluate(() => {
    const canvas = document.getElementById("view");
    const gl = canvas.getContext("webgl2");
    return {
      width: canvas.width,
      height: canvas.height,
      hasGl: !!gl,
      sample: window.__game.sample(),
      size: window.__game.canvasSize(),
    };
  });
  expect(info.hasGl).toBeTruthy();
  expect(info.width).toBeGreaterThan(100);
  expect(info.height).toBeGreaterThan(100);
  const luma = (info.sample[0] + info.sample[1] + info.sample[2]) / 3;
  expect(luma).toBeGreaterThan(4);
  expect(errors, errors.join("\n")).toEqual([]);
});

test("briefing can be dismissed", async ({ page }) => {
  await page.goto("/games/tactical-agent/");
  await page.waitForFunction(() => window.__game && window.__game.ready);
  expect(await page.evaluate(() => window.__game.mode)).toBe("briefing");
  for (let i = 0; i < 16; i++) {
    await page.keyboard.press("Enter");
    await page.waitForTimeout(80);
    const mode = await page.evaluate(() => window.__game.mode);
    if (mode === "play") break;
  }
  expect(await page.evaluate(() => window.__game.mode)).toBe("play");
});

test("player moves on key input", async ({ page }) => {
  await loadGame(page);
  const before = await page.evaluate(() => window.__game.player);
  await page.keyboard.down("KeyD");
  await page.waitForTimeout(400);
  await page.keyboard.up("KeyD");
  const after = await page.evaluate(() => window.__game.player);
  expect(after.x).toBeGreaterThan(before.x + 0.3);
});

test("a guard detects the player when in view", async ({ page }) => {
  await loadGame(page);
  await page.evaluate(() => {
    const guard = window.__game.guards.find((g) => g.id === "warehouse");
    window.__game.setGuard("warehouse", guard.x, guard.z, 0);
    window.__game.freezeGuard("warehouse");
    window.__game.setPlayer(guard.x, guard.z + 3.2, Math.PI);
  });
  await page.waitForFunction(() => {
    const guard = window.__game.guards.find((g) => g.id === "warehouse");
    return guard.state === "suspicious" || guard.state === "alert" || window.__game.alert;
  }, null, { timeout: 5000 });
  const state = await page.evaluate(() => window.__game.guards.find((g) => g.id === "warehouse").state);
  expect(["suspicious", "alert", "search"]).toContain(state);
});

test("shooting reduces ammo", async ({ page }) => {
  await loadGame(page);
  const before = await page.evaluate(() => window.__game.ammo);
  await page.keyboard.press("Space");
  await page.waitForTimeout(100);
  const after = await page.evaluate(() => window.__game.ammo);
  expect(after).toBe(before - 1);
});

test("reaching and disarming the bomb triggers mission complete", async ({ page }) => {
  await loadGame(page);
  await page.evaluate(() => {
    window.__game.neutralizeGuards();
    window.__game.teleportToBomb();
  });
  await page.keyboard.down("KeyE");
  await page.waitForFunction(() => window.__game.mode === "won", null, { timeout: 5000 });
  await page.keyboard.up("KeyE");
  expect(await page.evaluate(() => window.__game.mode)).toBe("won");
});

test("dying triggers game over", async ({ page }) => {
  await loadGame(page);
  await page.evaluate(() => window.__game.damage(200));
  await page.waitForFunction(() => window.__game.mode === "lost");
  expect(await page.evaluate(() => window.__game.mode)).toBe("lost");
});
