import { afterEach, test } from "node:test";
import assert from "node:assert/strict";
import {
  BloodyRpcErrorCode,
  close,
  focus,
  isNativeAvailable,
  setTitle,
} from "../src/index.ts";
import { expectRpcError, installWindow, removeWindow } from "./helpers.ts";

afterEach(() => {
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
