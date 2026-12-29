import { afterEach, test } from "node:test";
import assert from "node:assert/strict";
import {
  BloodyRpcErrorCode,
  WebviewWindow,
  clearMocks,
  close,
  createWindow,
  focus,
  getAllWindows,
  getByLabel,
  getCurrentWindow,
  isNativeAvailable,
  mockIPC,
  setTitle,
} from "../src/index.ts";
import {
  expectRpcError,
  expectSyncRpcError,
  installWindow,
  removeWindow,
} from "./helpers.ts";

afterEach(() => {
  clearMocks();
  removeWindow();
});

test("isNativeAvailable reflects native IPC transports", () => {
  assert.equal(isNativeAvailable(), false);
  installWindow({});
  assert.equal(isNativeAvailable(), false);
  installWindow({ __BLOODY_POST__: () => undefined });
  assert.equal(isNativeAvailable(), true);
  installWindow({
    webkit: { messageHandlers: { bloody: { postMessage: () => undefined } } },
  });
  assert.equal(isNativeAvailable(), true);
});

test("window controls dispatch JSON-RPC window commands", async () => {
  const commands: { cmd: string; params: Record<string, unknown> }[] = [];
  installWindow({
    __BLOODY_POST__: (envelope: unknown) => {
      const typed = envelope as { id: number; cmd: string; params: Record<string, unknown> };
      commands.push({ cmd: typed.cmd, params: typed.params });
      return Promise.resolve({ id: typed.id, result: null });
    },
  });
  await setTitle("Bloody Window");
  await close();
  await focus();
  assert.deepEqual(commands, [
    { cmd: "window.setTitle", params: { title: "Bloody Window" } },
    { cmd: "window.close", params: {} },
    { cmd: "window.focus", params: {} },
  ]);
});

test("window controls prefer direct __BLOODY_WINDOW__ bridge hooks", async () => {
  const calls: string[] = [];
  installWindow({
    __BLOODY_WINDOW__: {
      setTitle: (title: string) => {
        calls.push(`title:${title}`);
      },
      close: () => {
        calls.push("close");
      },
      focus: () => {
        calls.push("focus");
      },
    },
  });
  await setTitle("Direct");
  await close();
  await focus();
  assert.deepEqual(calls, ["title:Direct", "close", "focus"]);
});

test("window controls fall back to browser APIs outside native hosts", async () => {
  let closed = 0;
  let focused = 0;
  const documentObject = { title: "before" };
  installWindow({
    document: documentObject,
    close: () => {
      closed += 1;
    },
    focus: () => {
      focused += 1;
    },
  });
  await setTitle("after");
  await close();
  await focus();
  assert.equal(documentObject.title, "after");
  assert.equal(closed, 1);
  assert.equal(focused, 1);
});

test("setTitle validates input and rejects without any host", async () => {
  installWindow({ __BLOODY_POST__: () => Promise.resolve({ result: null }) });
  await expectRpcError(setTitle(42 as unknown as string), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(setTitle("bad\u0000title"), BloodyRpcErrorCode.InvalidParams);
  removeWindow();
  await expectRpcError(setTitle("orphan"), BloodyRpcErrorCode.TransportUnavailable);
  await expectRpcError(close(), BloodyRpcErrorCode.TransportUnavailable);
  await expectRpcError(focus(), BloodyRpcErrorCode.TransportUnavailable);
});

interface RecordedCall {
  readonly cmd: string;
  readonly args: Record<string, unknown>;
}

function installWindowMock(calls: RecordedCall[]): void {
  mockIPC((cmd, args) => {
    calls.push({ cmd, args });
    switch (cmd) {
      case "window.innerSize":
        return { width: 1280, height: 720, type: "Logical" };
      case "window.scaleFactor":
        return 2;
      case "window.theme":
        return "dark";
      case "window.availableMonitors":
        return [
          {
            name: "Built-in",
            size: { width: 1440, height: 900 },
            position: { x: 0, y: 0 },
            scaleFactor: 2,
            workArea: { position: { x: 0, y: 25 }, size: { width: 1440, height: 875 } },
          },
          { name: null, size: { width: 1920, height: 1080 }, position: { x: 1440, y: 0 }, scaleFactor: 1 },
        ];
      case "window.getAll":
        return ["main", "settings"];
      default:
        return null;
    }
  });
}

test("WebviewWindow sends label-scoped window commands", async () => {
  const calls: RecordedCall[] = [];
  installWindowMock(calls);
  const win = getByLabel("settings");
  assert.equal(win.label, "settings");
  assert.ok(win instanceof WebviewWindow);

  await win.show();
  await win.hide();
  await win.focus();
  await win.minimize();
  await win.unminimize();
  await win.maximize();
  await win.unmaximize();
  await win.setFullscreen(true);
  await win.center();
  await win.setTitle("Settings");
  await win.setSize({ width: 800, height: 600 });
  await win.setPosition({ x: 10, y: 20, type: "Logical" });
  await win.setMinSize({ width: 400, height: 300 });
  await win.setMaxSize({ width: 1600, height: 1200, type: "Physical" });
  await win.setResizable(true);
  await win.setDecorations(false);
  await win.setAlwaysOnTop(true);
  await win.setSkipTaskbar(true);
  await win.setShadow(false);
  await win.setTheme("dark");
  await win.startDragging();
  await win.openDevtools();
  await win.close();

  const expectedCommands = [
    "window.show",
    "window.hide",
    "window.focus",
    "window.minimize",
    "window.unminimize",
    "window.maximize",
    "window.unmaximize",
    "window.setFullscreen",
    "window.center",
    "window.setTitle",
    "window.setSize",
    "window.setPosition",
    "window.setMinSize",
    "window.setMaxSize",
    "window.setResizable",
    "window.setDecorations",
    "window.setAlwaysOnTop",
    "window.setSkipTaskbar",
    "window.setShadow",
    "window.setTheme",
    "window.startDragging",
    "window.openDevtools",
    "window.close",
  ];
  assert.deepEqual(
    calls.map((call) => call.cmd),
    expectedCommands,
  );
  for (const call of calls) {
    assert.equal(call.args.label, "settings");
  }
  const byCommand = (cmd: string): RecordedCall | undefined => calls.find((call) => call.cmd === cmd);
  assert.deepEqual(byCommand("window.setFullscreen")?.args, { label: "settings", fullscreen: true });
  assert.deepEqual(byCommand("window.setTitle")?.args, { label: "settings", title: "Settings" });
  assert.deepEqual(byCommand("window.setSize")?.args, {
    label: "settings",
    size: { width: 800, height: 600 },
  });
  assert.deepEqual(byCommand("window.setPosition")?.args, {
    label: "settings",
    position: { x: 10, y: 20, type: "Logical" },
  });
  assert.deepEqual(byCommand("window.setMaxSize")?.args, {
    label: "settings",
    size: { width: 1600, height: 1200, type: "Physical" },
  });
  assert.deepEqual(byCommand("window.setSkipTaskbar")?.args, { label: "settings", skipTaskbar: true });
  assert.deepEqual(byCommand("window.setShadow")?.args, { label: "settings", enable: false });
  assert.deepEqual(byCommand("window.setTheme")?.args, { label: "settings", theme: "dark" });
});

test("WebviewWindow reads size, scale, theme, and monitor metadata", async () => {
  const calls: RecordedCall[] = [];
  installWindowMock(calls);
  const win = getByLabel("settings");
  assert.deepEqual(await win.innerSize(), { width: 1280, height: 720, type: "Logical" });
  assert.equal(await win.scaleFactor(), 2);
  assert.equal(await win.theme(), "dark");
  const monitors = await win.availableMonitors();
  assert.equal(monitors.length, 2);
  assert.equal(monitors[0]?.name, "Built-in");
  assert.equal(monitors[0]?.scaleFactor, 2);
  assert.deepEqual(monitors[0]?.workArea, {
    position: { x: 0, y: 25 },
    size: { width: 1440, height: 875 },
  });
  assert.equal(monitors[1]?.name, null);
  assert.equal(monitors[1]?.workArea, undefined);
  assert.equal(calls[0]?.cmd, "window.innerSize");
  assert.deepEqual(calls.map((call) => call.cmd), [
    "window.innerSize",
    "window.scaleFactor",
    "window.theme",
    "window.availableMonitors",
  ]);
});

test("WebviewWindow validates method arguments and host responses", async () => {
  const calls: RecordedCall[] = [];
  installWindowMock(calls);
  const win = getByLabel("settings");
  expectSyncRpcError(() => new WebviewWindow(""), BloodyRpcErrorCode.InvalidParams);
  expectSyncRpcError(() => getByLabel("bad\u0000label"), BloodyRpcErrorCode.InvalidParams);
  expectSyncRpcError(
    () => new WebviewWindow("ok", null as unknown as object),
    BloodyRpcErrorCode.InvalidParams,
  );
  await expectRpcError(win.setFullscreen("yes" as unknown as boolean), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(win.setTitle(7 as unknown as string), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(
    win.setSize({ width: -1, height: 10 }),
    BloodyRpcErrorCode.InvalidParams,
  );
  await expectRpcError(
    win.setPosition({ x: Number.NaN, y: 0 }),
    BloodyRpcErrorCode.InvalidParams,
  );
  await expectRpcError(
    win.setSize({ width: 10, height: 10, type: "Other" as unknown as "Logical" }),
    BloodyRpcErrorCode.InvalidParams,
  );
  await expectRpcError(win.setTheme("blue" as unknown as "dark"), BloodyRpcErrorCode.InvalidParams);
  assert.equal(calls.length, 0);

  clearMocks();
  mockIPC((cmd) => {
    if (cmd === "window.theme") {
      return "blue";
    }
    if (cmd === "window.scaleFactor") {
      return 0;
    }
    if (cmd === "window.availableMonitors") {
      return "nope";
    }
    if (cmd === "window.innerSize") {
      return { width: 10 };
    }
    return null;
  });
  await expectRpcError(win.theme(), BloodyRpcErrorCode.ProtocolError);
  await expectRpcError(win.scaleFactor(), BloodyRpcErrorCode.ProtocolError);
  await expectRpcError(win.availableMonitors(), BloodyRpcErrorCode.ProtocolError);
  await expectRpcError(win.innerSize(), BloodyRpcErrorCode.InvalidParams);
});

test("getCurrentWindow, getByLabel, getAllWindows, and createWindow work together", async () => {
  installWindow({ __BLOODY_WINDOW_LABEL__: "editor" });
  assert.equal(getCurrentWindow().label, "editor");
  removeWindow();
  assert.equal(getCurrentWindow().label, "main");
  const calls: RecordedCall[] = [];
  installWindowMock(calls);
  const windows = await getAllWindows();
  assert.deepEqual(windows.map((entry) => entry.label), ["main", "settings"]);
  const created = await createWindow("preview", { title: "Preview", width: 640, height: 480 });
  assert.equal(created.label, "preview");
  const createCall = calls.find((call) => call.cmd === "window.create");
  assert.deepEqual(createCall?.args, {
    label: "preview",
    title: "Preview",
    width: 640,
    height: 480,
  });
  await expectRpcError(createWindow(""), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(
    createWindow("preview", null as unknown as object),
    BloodyRpcErrorCode.InvalidParams,
  );
  clearMocks();
  mockIPC(() => "bad");
  await expectRpcError(getAllWindows(), BloodyRpcErrorCode.ProtocolError);
});

test("WebviewWindow onCloseRequested and onFileDrop filter by label", async () => {
  const windowObject: Record<string, unknown> = {};
  installWindow(windowObject);
  const win = getByLabel("settings");
  const closeEvents: boolean[] = [];
  const unlistenClose = await win.onCloseRequested((event) => {
    event.preventDefault();
    closeEvents.push(event.isPreventDefault());
  });
  const dropEvents: { paths: readonly string[]; position: { readonly x: number; readonly y: number } | null }[] = [];
  const unlistenDrop = await win.onFileDrop((event) => {
    dropEvents.push({ paths: event.paths, position: event.position });
  });
  const emitBridge = windowObject.__BLOODY_EMIT__ as (...args: unknown[]) => void;
  assert.equal(typeof emitBridge, "function");
  emitBridge("window.close-requested", { label: "other" });
  emitBridge("window.close-requested", { label: "settings" });
  assert.deepEqual(closeEvents, [true]);
  emitBridge("window.file-drop", {
    label: "settings",
    paths: ["/tmp/a.png", "/tmp/b.png"],
    position: { x: 12, y: 34 },
  });
  emitBridge("window.file-drop", { label: "other", paths: ["/tmp/ignored"] });
  emitBridge("window.file-drop", ["/tmp/c.png"]);
  emitBridge("window.file-drop", { label: "settings", paths: [1] });
  assert.deepEqual(dropEvents, [
    { paths: ["/tmp/a.png", "/tmp/b.png"], position: { x: 12, y: 34 } },
    { paths: ["/tmp/c.png"], position: null },
  ]);
  unlistenClose();
  unlistenDrop();
  emitBridge("window.close-requested", { label: "settings" });
  emitBridge("window.file-drop", { label: "settings", paths: ["/tmp/after"] });
  assert.equal(closeEvents.length, 1);
  assert.equal(dropEvents.length, 2);
  await assert.rejects(win.onCloseRequested(null as unknown as () => void), TypeError);
  await assert.rejects(win.onFileDrop(null as unknown as () => void), TypeError);
});
