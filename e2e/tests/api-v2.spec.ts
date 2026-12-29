import { expect, test, type Page } from "@playwright/test";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

interface ChannelLike<T> {
  readonly id: number;
  readonly isClosed: boolean;
  onMessage(handler: (message: T) => void | Promise<void>): unknown;
  deliver(message: T): void;
  close(): void;
}

interface CloseRequestedLike {
  preventDefault(): void;
  isPreventDefault(): boolean;
}

interface FileDropLike {
  readonly paths: readonly string[];
  readonly position: { readonly x: number; readonly y: number } | null;
}

interface WindowLike {
  readonly label: string;
  onCloseRequested(handler: (event: CloseRequestedLike) => void): Promise<() => void>;
  onFileDrop(handler: (event: FileDropLike) => void): Promise<() => void>;
  setTitle(title: string): Promise<void>;
  setSize(size: { readonly width: number; readonly height: number }): Promise<void>;
  show(): Promise<void>;
  theme(): Promise<"light" | "dark">;
  innerSize(): Promise<{ readonly width: number; readonly height: number; readonly type?: string }>;
  scaleFactor(): Promise<number>;
}

interface SdkModuleLike {
  Channel: new <T>(id?: number) => ChannelLike<T>;
  WebviewWindow: new (label: string) => WindowLike;
  getCurrentWindow(): WindowLike;
  getAllWindows(): Promise<readonly WindowLike[]>;
}

interface RecordedEnvelope {
  readonly id?: unknown;
  readonly cmd?: unknown;
  readonly params?: unknown;
}

const REPO_ROOT = fileURLToPath(new URL("../../", import.meta.url));
const SDK_ENTRY_URL = `/@fs${join(REPO_ROOT, "sdk/src/index.ts").replaceAll("\\", "/")}`;

async function installWindowMockBridge(page: Page): Promise<void> {
  await page.addInitScript(() => {
    const runtime = window as unknown as Record<string, unknown>;
    const envelopes: Array<{ readonly id?: unknown; readonly cmd?: unknown; readonly params?: Record<string, unknown> }> = [];
    runtime.__BLOODY_TEST_V2_ENVELOPES__ = envelopes;
    runtime.__BLOODY_WINDOW_LABEL__ = "settings";
    runtime.__BLOODY_POST__ = (envelope: unknown) => {
      const record = envelope as {
        readonly id?: unknown;
        readonly cmd?: unknown;
        readonly params?: Record<string, unknown>;
      };
      envelopes.push(record);
      const cmd = typeof record.cmd === "string" ? record.cmd : "";
      let result: unknown = null;
      switch (cmd) {
        case "window.innerSize":
          result = { width: 1280, height: 720, type: "Logical" };
          break;
        case "window.scaleFactor":
          result = 2;
          break;
        case "window.theme":
          result = "dark";
          break;
        case "window.availableMonitors":
          result = [
            {
              name: "Built-in",
              size: { width: 1440, height: 900 },
              position: { x: 0, y: 0 },
              scaleFactor: 2,
              workArea: { position: { x: 0, y: 25 }, size: { width: 1440, height: 875 } },
            },
          ];
          break;
        case "window.getAll":
          result = ["main", "settings"];
          break;
        default:
          result = null;
          break;
      }
      return Promise.resolve({ id: record.id, result });
    };
  });
}

async function readRecordedEnvelopes(page: Page): Promise<readonly RecordedEnvelope[]> {
  const raw = await page.evaluate(() => {
    return (window as unknown as { __BLOODY_TEST_V2_ENVELOPES__?: unknown }).__BLOODY_TEST_V2_ENVELOPES__;
  });
  if (!Array.isArray(raw)) {
    throw new Error("Mock bridge did not record any JSON-RPC envelopes.");
  }
  return raw as RecordedEnvelope[];
}

test.describe("@bloody-web/api v2 browser contracts", () => {
  test("mocked Channel<T> queues, serializes, and closes", async ({ page }) => {
    await page.goto("/");

    const report = await page.evaluate(async (sdkUrl: string) => {
      const api = (await import(sdkUrl)) as unknown as SdkModuleLike;
      const channel = new api.Channel<number>(42);
      const syncReceived: number[] = [];
      channel.deliver(1);
      channel.deliver(2);
      channel.onMessage((value) => {
        syncReceived.push(value);
      });
      channel.deliver(3);
      channel.close();
      const closedAfterClose = channel.isClosed;
      channel.deliver(4);
      let closedOnMessageError = false;
      try {
        channel.onMessage(() => undefined);
      } catch (error) {
        closedOnMessageError = error instanceof Error;
      }
      let rangeError = false;
      try {
        void new api.Channel<number>(0);
      } catch (error) {
        rangeError = error instanceof RangeError;
      }
      const asyncChannel = new api.Channel<string>(43);
      const asyncReceived: string[] = [];
      asyncChannel.onMessage(async (value) => {
        await Promise.resolve();
        if (value === "boom") {
          throw new Error("handler failure");
        }
        asyncReceived.push(value);
      });
      asyncChannel.deliver("one");
      asyncChannel.deliver("boom");
      asyncChannel.deliver("two");
      await new Promise<void>((resolve) => {
        setTimeout(resolve, 25);
      });
      asyncChannel.close();
      return {
        id: channel.id,
        syncReceived,
        closedAfterClose,
        closedOnMessageError,
        rangeError,
        asyncReceived,
        asyncClosed: asyncChannel.isClosed,
      };
    }, SDK_ENTRY_URL);

    expect(report).toEqual({
      id: 42,
      syncReceived: [1, 2, 3],
      closedAfterClose: true,
      closedOnMessageError: true,
      rangeError: true,
      asyncReceived: ["one", "two"],
      asyncClosed: true,
    });
  });

  test("mocked WebviewWindow events are label-filtered and commands are label-scoped", async ({ page }) => {
    await installWindowMockBridge(page);
    await page.goto("/");

    const report = await page.evaluate(async (sdkUrl: string) => {
      const api = (await import(sdkUrl)) as unknown as SdkModuleLike;
      const win = new api.WebviewWindow("settings");
      const currentWindowLabel = api.getCurrentWindow().label;
      const closeRequests: boolean[] = [];
      const fileDrops: Array<{
        readonly paths: readonly string[];
        readonly position: { readonly x: number; readonly y: number } | null;
      }> = [];
      const unlistenClose = await win.onCloseRequested((event) => {
        event.preventDefault();
        closeRequests.push(event.isPreventDefault());
      });
      const unlistenDrop = await win.onFileDrop((event) => {
        fileDrops.push({
          paths: [...event.paths],
          position: event.position === null ? null : { x: event.position.x, y: event.position.y },
        });
      });
      const emitter = (window as unknown as { __BLOODY_EMIT__?: unknown }).__BLOODY_EMIT__;
      if (typeof emitter !== "function") {
        throw new Error("SDK did not install window.__BLOODY_EMIT__.");
      }
      const emit = emitter as (...args: unknown[]) => void;
      emit("window.close-requested", { label: "other" });
      emit("window.close-requested", { label: "settings" });
      emit("window.file-drop", {
        label: "settings",
        paths: ["/tmp/a.png", "/tmp/b.png"],
        position: { x: 12, y: 34 },
      });
      emit("window.file-drop", { label: "other", paths: ["/tmp/ignored.png"] });
      emit("window.file-drop", { label: "settings", paths: [1] });
      emit("window.file-drop", ["/tmp/c.png"]);
      const beforeUnlisten = { close: closeRequests.length, drop: fileDrops.length };
      unlistenClose();
      unlistenDrop();
      emit("window.close-requested", { label: "settings" });
      emit("window.file-drop", { label: "settings", paths: ["/tmp/after.png"] });
      await win.setTitle("Settings");
      await win.setSize({ width: 800, height: 600 });
      await win.show();
      const theme = await win.theme();
      const innerSize = await win.innerSize();
      const scaleFactor = await win.scaleFactor();
      const allWindows = await api.getAllWindows();
      return {
        label: win.label,
        currentWindowLabel,
        closeRequests,
        fileDrops,
        beforeUnlisten,
        afterUnlisten: { close: closeRequests.length, drop: fileDrops.length },
        theme,
        innerSize,
        scaleFactor,
        allWindowLabels: allWindows.map((entry) => entry.label),
      };
    }, SDK_ENTRY_URL);

    expect(report).toEqual({
      label: "settings",
      currentWindowLabel: "settings",
      closeRequests: [true],
      fileDrops: [
        { paths: ["/tmp/a.png", "/tmp/b.png"], position: { x: 12, y: 34 } },
        { paths: ["/tmp/c.png"], position: null },
      ],
      beforeUnlisten: { close: 1, drop: 2 },
      afterUnlisten: { close: 1, drop: 2 },
      theme: "dark",
      innerSize: { width: 1280, height: 720, type: "Logical" },
      scaleFactor: 2,
      allWindowLabels: ["main", "settings"],
    });

    const envelopes = await readRecordedEnvelopes(page);
    for (const envelope of envelopes) {
      expect(typeof envelope.id).toBe("number");
    }
    expect(envelopes.map(({ cmd, params }) => ({ cmd, params }))).toEqual([
      { cmd: "window.setTitle", params: { label: "settings", title: "Settings" } },
      { cmd: "window.setSize", params: { label: "settings", size: { width: 800, height: 600 } } },
      { cmd: "window.show", params: { label: "settings" } },
      { cmd: "window.theme", params: { label: "settings" } },
      { cmd: "window.innerSize", params: { label: "settings" } },
      { cmd: "window.scaleFactor", params: { label: "settings" } },
      { cmd: "window.getAll", params: {} },
    ]);
  });
});
