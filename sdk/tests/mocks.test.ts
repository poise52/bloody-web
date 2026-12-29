import { afterEach, test } from "node:test";
import assert from "node:assert/strict";
import {
  BloodyRpcError,
  BloodyRpcErrorCode,
  Channel,
  clearMocks,
  emit,
  invoke,
  listen,
  mockIPC,
} from "../src/index.ts";
import { expectRpcError, installWindow, removeWindow } from "./helpers.ts";

afterEach(() => {
  clearMocks();
  removeWindow();
});

test("mockIPC routes invoke commands and supports async results", async () => {
  const calls: { cmd: string; args: Record<string, unknown> }[] = [];
  mockIPC(async (cmd, args) => {
    calls.push({ cmd, args });
    if (cmd === "math.add") {
      return Number(args.a) + Number(args.b);
    }
    return null;
  });
  assert.equal(await invoke<number>("math.add", { a: 2, b: 3 }), 5);
  assert.deepEqual(calls, [{ cmd: "math.add", args: { a: 2, b: 3 } }]);
});

test("mockIPC takes precedence over window transport and maps errors", async () => {
  installWindow({
    __BLOODY_POST__: () => {
      throw new Error("window transport should not be used");
    },
  });
  mockIPC((cmd) => {
    if (cmd === "denied") {
      throw new BloodyRpcError(BloodyRpcErrorCode.PermissionDenied, "denied by mock");
    }
    if (cmd === "plain-error") {
      throw new Error("plain failure");
    }
    return "ok";
  });
  assert.equal(await invoke<string>("allowed"), "ok");
  const denied = await expectRpcError(invoke("denied"), BloodyRpcErrorCode.PermissionDenied);
  assert.equal(denied.message, "denied by mock");
  const plain = await expectRpcError(invoke("plain-error"), BloodyRpcErrorCode.InternalError);
  assert.equal(plain.message, "plain failure");
});

test("clearMocks removes mock transport, listeners, and active channels", async () => {
  mockIPC(() => "mocked");
  assert.equal(await invoke<string>("ping"), "mocked");
  installWindow({});
  let received = 0;
  listen("tick", () => {
    received += 1;
  });
  const channel = new Channel<number>();
  clearMocks();
  channel.deliver(1);
  assert.equal(channel.isClosed, true);
  const windowObject = (globalThis as unknown as { window?: { __BLOODY_EMIT__?: unknown } }).window;
  const emitter = windowObject?.__BLOODY_EMIT__;
  assert.equal(typeof emitter, "function");
  (emitter as (...args: unknown[]) => void)("tick", { n: 1 });
  assert.equal(received, 0);
  await expectRpcError(invoke("ping"), BloodyRpcErrorCode.TransportUnavailable);
});

test("mockIPC validates callback and supports shouldMockEvents", async () => {
  assert.throws(() => mockIPC(null as unknown as () => unknown), TypeError);
  const calls: string[] = [];
  mockIPC(
    (cmd) => {
      calls.push(cmd);
      return null;
    },
    { shouldMockEvents: true },
  );
  await emit("custom", { value: 1 });
  assert.deepEqual(calls, ["event.emit"]);
});
