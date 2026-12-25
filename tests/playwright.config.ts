import { defineConfig } from '@playwright/test';

export default defineConfig({
  testDir: '.',
  snapshotDir: './visual/snapshots',
  // Platform-free names: headless SwiftShader renders near-identically on all OSes
  snapshotPathTemplate: '{snapshotDir}/{testFileName}-snapshots/{arg}{ext}',
  // GitHub's runners are slower
  timeout: process.env.CI ? 120000 : 30000,
  retries: process.env.CI ? 1 : 0,
  expect: {
    // SwiftShader takes a while over the floor and its blended shadows
    timeout: process.env.CI ? 60000 : 15000,
    toHaveScreenshot: {
      // Output is byte-identical on one machine; headroom is for cross-platform
      // rasterization noise only. A ball is ~500 px — keep the budget below that.
      maxDiffPixels: 100,
    },
  },
  use: {
    browserName: 'chromium',
    headless: true,
    viewport: { width: 800, height: 600 },
  },
  webServer: [
    {
      command: 'python3 -m http.server 8080 -d visual',
      port: 8080,
      reuseExistingServer: !process.env.CI,
    },
    {
      // The web app's dev server, off Vite's default port so it never reuses another checkout's
      command: 'npx vite --port 5180 --strictPort',
      cwd: '../src/jmwasm/ui',
      port: 5180,
      reuseExistingServer: !process.env.CI,
    },
  ],
  reporter: process.env.CI ? [['list'], ['github'], ['html']] : 'html',
});
