import { afterEach, test } from "node:test";
import assert from "node:assert/strict";
import {
  clipboard,
  dialog,
  fs,
  http,
  log,
  notification,
  opener,
  os,
  process as processPlugin,
  secrets,
  shell,
  shortcuts,
  sql,
  store,
  tray,
  updater,
  windowState,
} from "../src/plugins.ts";
import { clearMocks, mockIPC } from "../src/mocks.ts";
import { BloodyRpcErrorCode } from "../src/ipc.ts";
import { expectRpcError } from "./helpers.ts";

interface Call {
  readonly cmd: string;
  readonly args: Record<string, unknown>;
}

afterEach(() => {
  clearMocks();
});

function installPluginMock(calls: Call[]): void {
  mockIPC((cmd, args) => {
    calls.push({ cmd, args });
    switch (cmd) {
      case "fs.readTextFile":
        return "hello";
      case "fs.readFile":
        return [1, 2, 3];
      case "fs.exists":
        return true;
      case "fs.readDir":
        return [{ name: "a.txt", isDirectory: false, isFile: true, isSymlink: false }];
      case "fs.stat":
        return { isFile: true, isDirectory: false, isSymlink: false, size: 12, mtime: 100, birthtime: null };
      case "dialog.open":
        return "/tmp/open";
      case "dialog.save":
        return "/tmp/save";
      case "dialog.message":
      case "dialog.ask":
      case "dialog.confirm":
        return true;
      case "clipboard.readText":
        return "clip";
      case "notification.isPermissionGranted":
        return true;
      case "notification.requestPermission":
        return "granted";
      case "shortcuts.isRegistered":
        return true;
      case "shell.execute":
        return { code: 0, stdout: "ok", stderr: "" };
      case "store.get":
        return { count: 2 };
      case "store.keys":
        return ["a", "b"];
      case "store.entries":
        return { a: 1 };
      case "sql.execute":
        return { rowsAffected: 1, lastInsertId: 7 };
      case "sql.select":
        return [{ id: 1 }];
      case "http.fetch":
        return {
          status: 200,
          headers: { "content-type": "text/plain" },
          data: [104, 105],
          url: "https://example.test/",
        };
      case "os.platform":
        return "macos";
      case "os.version":
        return "15.0";
      case "os.arch":
        return "arm64";
      case "os.hostname":
        return "host";
      case "windowState.get":
        return { width: 800, height: 600, x: 0, y: 0, maximized: false };
      case "updater.check":
        return { version: "1.0.1", currentVersion: "1.0.0", date: "2026-01-01", body: "notes" };
      case "secrets.get":
        return "s3cr3t";
      case "secrets.has":
        return true;
      default:
        return null;
    }
  });
}

test("plugin wrappers invoke expected commands and return typed results", async () => {
  const calls: Call[] = [];
  installPluginMock(calls);

  assert.equal(await fs.readTextFile("/tmp/a.txt", { dir: 1 }), "hello");
  const bytes = await fs.readFile("/tmp/a.bin");
  assert.ok(bytes instanceof Uint8Array);
  assert.deepEqual([...bytes], [1, 2, 3]);
  await fs.writeTextFile("/tmp/a.txt", "content", { baseDir: 2 });
  await fs.writeFile("/tmp/a.bin", new Uint8Array([4, 5]));
  assert.equal(await fs.exists("/tmp/a.txt"), true);
  await fs.mkdir("/tmp/dir", { recursive: true });
  await fs.remove("/tmp/dir", { recursive: true });
  await fs.rename("/tmp/old", "/tmp/new");
  const entries = await fs.readDir("/tmp");
  assert.equal(entries.length, 1);
  const info = await fs.stat("/tmp/a.txt");
  assert.equal(info.size, 12);
  await fs.copyFile("/tmp/a", "/tmp/b");

  assert.equal(await dialog.open({ title: "Pick" }), "/tmp/open");
  assert.equal(await dialog.save({ defaultPath: "/tmp/x" }), "/tmp/save");
  assert.equal(await dialog.message("hi", { kind: "info" }), true);
  assert.equal(await dialog.ask("ok?", { title: "Ask" }), true);
  assert.equal(await dialog.confirm("sure?", { okLabel: "Yes" }), true);

  await clipboard.writeText("copied");
  assert.equal(await clipboard.readText(), "clip");

  assert.equal(await notification.isPermissionGranted(), true);
  assert.equal(await notification.requestPermission(), "granted");
  await notification.sendNotification({ title: "Title", body: "Body" });

  await tray.setMenu([{ id: "open", text: "Open", enabled: true }]);
  await tray.setTooltip("Bloody");
  await tray.setIcon(new Uint8Array([1, 2]));
  await tray.setIcon("icon.png");
  await tray.setVisible(true);
  await tray.destroy();

  await shortcuts.register("CmdOrCtrl+K", "open-palette");
  await shortcuts.unregister("CmdOrCtrl+K");
  await shortcuts.unregisterAll();
  assert.equal(await shortcuts.isRegistered("CmdOrCtrl+K"), true);

  await shell.open("https://example.test");
  await shell.open("/tmp/file.txt", "TextEdit");
  const output = await shell.execute("echo", ["hi"], { cwd: "/tmp" });
  assert.equal(output.code, 0);
  assert.equal(output.stdout, "ok");

  await opener.openUrl("https://example.test");
  await opener.openPath("/tmp/file.txt");
  await opener.revealItemInDir("/tmp/file.txt");

  const stored = await store.get<{ count: number }>("counter");
  assert.deepEqual(stored, { count: 2 });
  await store.set("counter", { count: 3 });
  await store.delete("counter");
  await store.clear();
  assert.deepEqual(await store.keys(), ["a", "b"]);
  assert.deepEqual(await store.entries<number>(), { a: 1 });

  const sqlResult = await sql.execute("UPDATE t SET x = ?", [1]);
  assert.equal(sqlResult.rowsAffected, 1);
  assert.equal(sqlResult.lastInsertId, 7);
  const rows = await sql.select<{ id: number }>("SELECT id FROM t", [], { transaction: true });
  assert.deepEqual(rows, [{ id: 1 }]);

  const response = await http.fetch({
    url: "https://example.test/",
    method: "POST",
    headers: { "content-type": "text/plain" },
    body: new Uint8Array([1, 2]),
    timeoutMs: 500,
  });
  assert.equal(response.status, 200);
  assert.equal(response.headers["content-type"], "text/plain");
  assert.ok(response.data instanceof Uint8Array);
  assert.deepEqual([...response.data], [104, 105]);
  assert.equal(response.url, "https://example.test/");

  assert.equal(await os.platform(), "macos");
  assert.equal(await os.version(), "15.0");
  assert.equal(await os.arch(), "arm64");
  assert.equal(await os.hostname(), "host");

  await windowState.save("main");
  await windowState.restore("main");
  const snapshot = await windowState.get("main");
  assert.equal(snapshot?.width, 800);

  await processPlugin.exit(3);
  await processPlugin.relaunch();

  const update = await updater.check({ channel: "stable" });
  assert.equal(update?.version, "1.0.1");
  await updater.install();

  await log.trace("t");
  await log.debug("d");
  await log.info("i");
  await log.warn("w");
  await log.error("e");

  assert.equal(await secrets.get("api.key"), "s3cr3t");
  await secrets.set("api.key", "value");
  await secrets.delete("api.key");
  assert.equal(await secrets.has("api.key"), true);

  const seenCommands = new Set(calls.map((call) => call.cmd));
  const expectedCommands = [
    "fs.readTextFile",
    "fs.readFile",
    "fs.writeTextFile",
    "fs.writeFile",
    "fs.exists",
    "fs.mkdir",
    "fs.remove",
    "fs.rename",
    "fs.readDir",
    "fs.stat",
    "fs.copyFile",
    "dialog.open",
    "dialog.save",
    "dialog.message",
    "dialog.ask",
    "dialog.confirm",
    "clipboard.writeText",
    "clipboard.readText",
    "notification.isPermissionGranted",
    "notification.requestPermission",
    "notification.send",
    "tray.setMenu",
    "tray.setTooltip",
    "tray.setIcon",
    "tray.setVisible",
    "tray.destroy",
    "shortcuts.register",
    "shortcuts.unregister",
    "shortcuts.unregisterAll",
    "shortcuts.isRegistered",
    "shell.open",
    "shell.execute",
    "opener.openUrl",
    "opener.openPath",
    "opener.revealItemInDir",
    "store.get",
    "store.set",
    "store.delete",
    "store.clear",
    "store.keys",
    "store.entries",
    "sql.execute",
    "sql.select",
    "http.fetch",
    "os.platform",
    "os.version",
    "os.arch",
    "os.hostname",
    "windowState.save",
    "windowState.restore",
    "windowState.get",
    "process.exit",
    "process.relaunch",
    "updater.check",
    "updater.install",
    "log.write",
    "secrets.get",
    "secrets.set",
    "secrets.delete",
    "secrets.has",
  ];
  for (const command of expectedCommands) {
    assert.ok(seenCommands.has(command), `missing plugin command ${command}`);
  }

  const writeFileCall = calls.find((call) => call.cmd === "fs.writeFile");
  assert.deepEqual(writeFileCall?.args, { path: "/tmp/a.bin", data: [4, 5] });
  const renameCall = calls.find((call) => call.cmd === "fs.rename");
  assert.deepEqual(renameCall?.args, { oldPath: "/tmp/old", newPath: "/tmp/new" });
  const dialogOpenCall = calls.find((call) => call.cmd === "dialog.open");
  assert.deepEqual(dialogOpenCall?.args, { title: "Pick" });
  const shellCall = calls.find((call) => call.cmd === "shell.execute");
  assert.deepEqual(shellCall?.args, { program: "echo", args: ["hi"], cwd: "/tmp" });
  const logCall = calls.find((call) => call.cmd === "log.write");
  assert.deepEqual(logCall?.args, { level: "trace", message: "t" });
  const exitCall = calls.find((call) => call.cmd === "process.exit");
  assert.deepEqual(exitCall?.args, { code: 3 });
  const httpCall = calls.find((call) => call.cmd === "http.fetch");
  assert.deepEqual(httpCall?.args, {
    url: "https://example.test/",
    method: "POST",
    headers: { "content-type": "text/plain" },
    body: [1, 2],
    timeoutMs: 500,
  });
  const windowStateGetCall = calls.find((call) => call.cmd === "windowState.get");
  assert.deepEqual(windowStateGetCall?.args, { label: "main" });
});

test("plugin wrappers reject invalid arguments with typed errors", async () => {
  const calls: Call[] = [];
  installPluginMock(calls);
  await expectRpcError(fs.readTextFile(""), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(fs.writeTextFile("/tmp/a", 1 as unknown as string), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(fs.writeFile("/tmp/a", "nope" as unknown as Uint8Array), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(dialog.message(null as unknown as string), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(clipboard.writeText(1 as unknown as string), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(
    notification.sendNotification({ title: 1 } as unknown as { title: string }),
    BloodyRpcErrorCode.InvalidParams,
  );
  await expectRpcError(tray.setVisible("yes" as unknown as boolean), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(tray.setIcon(42 as unknown as Uint8Array), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(shell.execute("echo", [1] as unknown as string[]), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(secrets.set("key", 1 as unknown as string), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(processPlugin.exit(1.5), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(secrets.get(""), BloodyRpcErrorCode.InvalidParams);
  await expectRpcError(http.fetch({ url: "" }), BloodyRpcErrorCode.InvalidParams);
  assert.equal(calls.length, 0);
});

test("plugin wrappers validate host responses", async () => {
  mockIPC((cmd) => {
    if (cmd === "sql.select") {
      return "not-an-array";
    }
    if (cmd === "http.fetch") {
      return { status: "oops" };
    }
    if (cmd === "fs.readFile") {
      return "not-bytes";
    }
    return null;
  });
  await expectRpcError(sql.select("SELECT 1"), BloodyRpcErrorCode.ProtocolError);
  await expectRpcError(http.fetch({ url: "https://example.test" }), BloodyRpcErrorCode.ProtocolError);
  await expectRpcError(fs.readFile("/tmp/x"), BloodyRpcErrorCode.ProtocolError);
  clearMocks();
  mockIPC(() => ({ status: 204, headers: {}, data: undefined, url: "https://example.test" }));
  const empty = await http.fetch({ url: "https://example.test" });
  assert.equal(empty.data.byteLength, 0);
  assert.equal(empty.url, "https://example.test");
});
