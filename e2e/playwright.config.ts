import { defineConfig, devices } from "@playwright/test";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

type TemplateName = "vanilla" | "react" | "vue" | "svelte" | "solid";

interface TemplateServer {
  readonly name: TemplateName;
  readonly port: number;
}

const TEMPLATE_SERVERS: readonly TemplateServer[] = [
  { name: "vanilla", port: 4310 },
  { name: "react", port: 4311 },
  { name: "vue", port: 4312 },
  { name: "svelte", port: 4313 },
  { name: "solid", port: 4314 },
];

const HOST = "127.0.0.1";
const REPO_ROOT = fileURLToPath(new URL("../", import.meta.url));

function baseUrl(port: number): string {
  return `http://${HOST}:${port}`;
}

function requireDevice(name: string) {
  const device = devices[name];
  if (device === undefined) {
    throw new Error(`Missing Playwright device descriptor: ${name}`);
  }
  return device;
}

const desktopChrome = requireDevice("Desktop Chrome");
const workers = process.env.CI ? 1 : undefined;

export default defineConfig({
  testDir: "./tests",
  fullyParallel: true,
  forbidOnly: Boolean(process.env.CI),
  retries: process.env.CI ? 2 : 0,
  ...(workers === undefined ? {} : { workers }),
  reporter: [
    ["list"],
    ["html", { outputFolder: "playwright-report", open: "never" }],
  ],
  outputDir: "test-results",
  timeout: 30_000,
  expect: { timeout: 5_000 },
  use: {
    trace: "on-first-retry",
    screenshot: "only-on-failure",
    video: "retain-on-failure",
  },
  webServer: TEMPLATE_SERVERS.map((server) => ({
    command: `npm --prefix "${join(REPO_ROOT, "templates", server.name)}" run dev -- --host ${HOST} --port ${server.port} --strictPort`,
    url: baseUrl(server.port),
    reuseExistingServer: process.env.CI === undefined,
    timeout: 120_000,
  })),
  projects: TEMPLATE_SERVERS.map((server) => ({
    name: server.name,
    use: {
      ...desktopChrome,
      baseURL: baseUrl(server.port),
    },
  })),
});
