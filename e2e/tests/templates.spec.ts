import { expect, test, type Page } from "@playwright/test";
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";

type TemplateName = "vanilla" | "react" | "vue" | "svelte" | "solid";

interface RecordedEnvelope {
  readonly id?: unknown;
  readonly cmd?: unknown;
  readonly params?: unknown;
}

const TEMPLATE_NAMES: readonly TemplateName[] = ["vanilla", "react", "vue", "svelte", "solid"];

function resolveTemplateName(projectName: string): TemplateName {
  const matched = TEMPLATE_NAMES.find((name) => name === projectName);
  if (matched === undefined) {
    throw new Error(`Unknown Playwright project: ${projectName}`);
  }
  return matched;
}

async function installMockBridge(page: Page): Promise<void> {
  await page.addInitScript(() => {
    const runtime = window as unknown as Record<string, unknown>;
    const envelopes: unknown[] = [];
    const resolvers: Array<(value: unknown) => void> = [];
    runtime.__BLOODY_TEST_ENVELOPES__ = envelopes;
    runtime.__BLOODY_TEST_RESOLVE__ = () => {
      const resolve = resolvers.shift();
      if (resolve === undefined) {
        return false;
      }
      const envelope = envelopes.at(-1) as
        | { readonly id?: unknown; readonly params?: { readonly message?: unknown } }
        | undefined;
      const message = envelope?.params?.message;
      resolve({
        id: envelope?.id,
        result: { pong: true, echo: typeof message === "string" ? message : null },
      });
      return true;
    };
    runtime.__BLOODY_POST__ = (envelope: unknown) => {
      envelopes.push(envelope);
      return new Promise((resolve) => {
        resolvers.push((value) => resolve(value));
      });
    };
  });
}

async function resolvePendingPing(page: Page): Promise<boolean> {
  return page.evaluate(() => {
    const resolver = (window as unknown as { __BLOODY_TEST_RESOLVE__?: unknown }).__BLOODY_TEST_RESOLVE__;
    return typeof resolver === "function" ? Boolean((resolver as () => unknown)()) : false;
  });
}

async function readRecordedEnvelopes(page: Page): Promise<readonly RecordedEnvelope[]> {
  const raw = await page.evaluate(() => {
    return (window as unknown as { __BLOODY_TEST_ENVELOPES__?: unknown }).__BLOODY_TEST_ENVELOPES__;
  });
  if (!Array.isArray(raw)) {
    throw new Error("Mock bridge did not record any JSON-RPC envelopes.");
  }
  return raw as RecordedEnvelope[];
}

function pingButton(page: Page) {
  return page.getByRole("button", { name: /^Ping/ });
}

function replyOutput(page: Page) {
  return page.getByRole("region", { name: "Latest reply" }).locator("[data-source]");
}

test.describe("starter templates", () => {
  test("index.html is CSP-clean with external module scripts only", async ({}, testInfo) => {
    const templateName = resolveTemplateName(testInfo.project.name);
    const htmlPath = fileURLToPath(new URL(`../../templates/${templateName}/index.html`, import.meta.url));
    const html = readFileSync(htmlPath, "utf8");

    const scripts = Array.from(html.matchAll(/<script\b([^>]*)>([\s\S]*?)<\/script\s*>/gi));
    expect(scripts.length).toBeGreaterThan(0);
    for (const script of scripts) {
      const attributes = script[1] ?? "";
      const body = script[2] ?? "";
      expect(attributes).toMatch(/\bsrc\s*=\s*["']\/[^"']+["']/);
      expect(attributes).toMatch(/\btype\s*=\s*["']module["']/);
      expect(body.trim()).toBe("");
    }

    expect(html).not.toMatch(/\son[a-z]+\s*=/i);
    expect(html).not.toMatch(/\sstyle\s*=/i);
    expect(html).not.toMatch(/<style\b/i);
    expect(html).not.toMatch(/javascript:/i);
  });

  test("renders semantic landmarks, labelled controls, and live status regions", async ({ page }) => {
    await page.goto("/");

    await expect(page.getByRole("banner")).toBeVisible();
    await expect(page.getByRole("main")).toBeVisible();
    await expect(page.getByRole("contentinfo")).toBeVisible();
    await expect(page.getByRole("heading", { level: 1, name: "bloody-web starter" })).toBeVisible();
    await expect(page.getByRole("heading", { level: 2, name: "Latest reply" })).toBeVisible();

    const skipLink = page.getByRole("link", { name: "Skip to content" });
    await expect(skipLink).toHaveAttribute("href", "#main");
    await skipLink.focus();
    await expect(skipLink).toBeFocused();

    const messageInput = page.getByLabel("Message");
    await expect(messageInput).toBeVisible();
    await expect(messageInput).toHaveValue("hello");
    await expect(page.getByRole("textbox", { name: "Message" })).toHaveAttribute("aria-describedby", "ping-hint");
    const submitButton = page.getByRole("button", { name: "Ping backend" });
    await expect(submitButton).toBeVisible();
    await expect(submitButton).toBeEnabled();

    const status = page.getByRole("status");
    await expect(status).toBeVisible();
    await expect(status).toHaveAttribute("aria-live", "polite");
    await expect(status).toHaveAttribute("aria-atomic", "true");
    await expect(status).toHaveText("Ready.");

    const reply = replyOutput(page);
    await expect(reply).toHaveAttribute("data-source", "idle");
    await expect(reply).toHaveText("No reply yet.");
  });

  test("mocks window.__BLOODY_POST__ for a JSON-RPC ping round-trip", async ({ page }) => {
    await installMockBridge(page);
    await page.goto("/");

    const messageInput = page.getByLabel("Message");
    await messageInput.fill("wave-4d");
    await page.getByRole("button", { name: "Ping backend" }).click();

    await expect(pingButton(page)).toBeDisabled();
    await expect(page.locator("form")).toHaveAttribute("aria-busy", "true");
    const status = page.getByRole("status");
    await expect(status).toHaveText("Pinging backend…");
    const reply = replyOutput(page);
    await expect(reply).toHaveAttribute("data-source", "pending");
    await expect(reply).toHaveText("Waiting for the ping command…");

    expect(await resolvePendingPing(page)).toBe(true);

    await expect(pingButton(page)).toBeEnabled();
    await expect(page.locator("form")).not.toHaveAttribute("aria-busy", "true");
    await expect(status).toHaveText("Reply received from the Blood backend.");
    await expect(reply).toHaveAttribute("data-source", "native");
    await expect(reply).toContainText('"pong": true');
    await expect(reply).toContainText('"echo": "wave-4d"');

    const envelopes = await readRecordedEnvelopes(page);
    expect(envelopes).toHaveLength(1);
    const envelope = envelopes[0];
    expect(envelope).toBeDefined();
    expect(typeof envelope?.id).toBe("number");
    expect(envelope?.cmd).toBe("ping");
    expect(envelope?.params).toEqual({ message: "wave-4d" });
  });

  test("falls back to browser preview when __BLOODY_POST__ is unavailable", async ({ page }) => {
    await page.addInitScript(() => {
      const runtime = window as unknown as Record<string, unknown>;
      delete runtime.__BLOODY_POST__;
    });
    await page.goto("/");

    await page.getByLabel("Message").fill("offline-check");
    await page.getByRole("button", { name: "Ping backend" }).click();

    const status = page.getByRole("status");
    await expect(status).toHaveText("Preview reply generated in the browser.");
    const reply = replyOutput(page);
    await expect(reply).toHaveAttribute("data-source", "preview");
    await expect(reply).toContainText('Preview mode received "offline-check".');
    await expect(reply).toContainText("window.__BLOODY_POST__ is not installed.");
    await expect(pingButton(page)).toBeEnabled();
  });
});
