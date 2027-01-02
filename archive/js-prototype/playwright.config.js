import { defineConfig } from "@playwright/test";

export default defineConfig({
  testDir: "./games/tactical-agent/e2e",
  timeout: 30000,
  fullyParallel: false,
  retries: 0,
  use: {
    baseURL: "http://127.0.0.1:4173",
    headless: true,
    viewport: { width: 1280, height: 720 },
    launchOptions: {
      args: [
        "--use-gl=angle",
        "--use-angle=swiftshader",
        "--enable-webgl",
        "--ignore-gpu-blocklist",
      ],
    },
  },
  webServer: {
    command: "node server.js",
    url: "http://127.0.0.1:4173/games/tactical-agent/",
    reuseExistingServer: true,
    timeout: 15000,
  },
});
