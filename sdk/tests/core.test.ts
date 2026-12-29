import { afterEach, test } from "node:test";
import assert from "node:assert/strict";
import {
  BloodyRpcErrorCode,
  Channel,
  encodeBinaryFrame,
  invoke,
  invokeWithId,
  cancelCommand,
} from "../src/core.ts";
import { clearMocks, mockIPC } from "../src/mocks.ts";
import { expectRpcError, installWindow, removeWindow } from "./helpers.ts";

afterEach(() => {
  clearMocks();
  removeWindow();
});

test("core subpath re-exports binary and ipc helpers", () => {
  assert.equal(typeof encodeBinaryFrame, "function");
  assert.equal(typeof invoke, "function");
  assert.equal(typeof invokeWithId, "function");
  assert.equal(typeof cancelCommand, "function");
  assert.equal(typeof Channel, "function");
});

test("Channel queues messages and delivers in order with sync handlers", () => {
  const channel = new Channel<number>(42);
  assert.equal(channel.id, 42);
  const seen: number[] = [];
  channel.deliver(1);
  channel.deliver(2);
  channel.onMessage((value) => {
    seen.push(value);
  });
  assert.equal(channel.onmessage !== undefined, true);
  assert.deepEqual(seen, [1, 2]);
  channel.deliver(3);
  assert.deepEqual(seen, [1, 2, 3]);
  channel.close();
  assert.equal(channel.isClosed, true);
  channel.deliver(4);
  assert.deepEqual(seen, [1, 2, 3]);
});

test("Channel serializes async handlers and continues after failures", () => {
  const channel = new Channel<string>();
  const seen: string[] = [];
  channel.onMessage(async (value) => {
    await new Promise((resolve) => setTimeout(resolve, 5));
    if (value === "boom") {
      throw new Error("handler failure");
    }
    seen.push(value);
  });
  channel.deliver("one");
  channel.deliver("boom");
  channel.deliver("two");
  return new Promise<void>((resolve) => {
    setTimeout(() => {
      assert.deepEqual(seen, ["one", "two"]);
      channel.close();
      resolve();
    }, 60);
  });
});

test("Channel validates ids and closed state", () => {
  assert.throws(() => new Channel<number>(0), RangeError);
  assert.throws(() => new Channel<number>(1.5), RangeError);
  const channel = new Channel<number>();
  assert.ok(channel.id >= 1);
  channel.onmessage = (value) => {
    void value;
  };
  assert.equal(typeof channel.onmessage, "function");
  channel.onmessage = undefined;
  assert.equal(channel.onmessage, undefined);
  assert.throws(() => channel.onMessage(null as unknown as () => void), TypeError);
  channel.close();
  assert.throws(() => channel.onMessage(() => undefined), Error);
  channel.close();
});

test("invokeWithId exposes callId and cancelCommand rejects pending calls", async () => {
  const observedCommands: string[] = [];
  mockIPC((cmd) => {
    observedCommands.push(cmd);
    return new Promise(() => undefined);
  });
  const handle = invokeWithId<string>("slow.command", { step: 1 }, { timeoutMs: 2000 });
  assert.ok(handle.callId > 0);
  await Promise.resolve();
  assert.deepEqual(observedCommands, ["slow.command"]);
  assert.equal(cancelCommand(handle.callId), true);
  const error = await expectRpcError(handle.promise, BloodyRpcErrorCode.RequestAborted);
  assert.ok(error.message.includes("cancelled"));
  assert.equal(cancelCommand(handle.callId), false);
  assert.equal(cancelCommand(0), false);
  assert.equal(cancelCommand(-3), false);
  assert.equal(cancelCommand(Number.NaN), false);
});

test("AbortSignal rejects pre-aborted and in-flight invocations", async () => {
  mockIPC(() => new Promise(() => undefined));
  const pre = new AbortController();
  pre.abort();
  await expectRpcError(invoke("pre.aborted", {}, { signal: pre.signal }), BloodyRpcErrorCode.RequestAborted);
  const preHandle = invokeWithId("pre.aborted", {}, { signal: pre.signal });
  assert.equal(preHandle.callId, 0);
  await expectRpcError(preHandle.promise, BloodyRpcErrorCode.RequestAborted);
  const controller = new AbortController();
  const pending = invoke("in.flight", {}, { signal: controller.signal, timeoutMs: 2000 });
  controller.abort();
  await expectRpcError(pending, BloodyRpcErrorCode.RequestAborted);
});

test("invokeWithId returns zero callId on invalid request", async () => {
  const handle = invokeWithId("bad\u0000cmd");
  assert.equal(handle.callId, 0);
  await expectRpcError(handle.promise, BloodyRpcErrorCode.InvalidRequest);
});

test("Channel works with mock IPC transport values", async () => {
  mockIPC((cmd, args) => {
    assert.equal(cmd, "channel.echo");
    return { args, channelId: 7 };
  });
  installWindow({});
  const result = await invoke<{ args: { x: number }; channelId: number }>("channel.echo", { x: 1 });
  assert.deepEqual(result, { args: { x: 1 }, channelId: 7 });
  const channel = new Channel<number>();
  const received: number[] = [];
  channel.onMessage((value) => {
    received.push(value);
  });
  channel.deliver(10);
  channel.deliver(11);
  assert.deepEqual(received, [10, 11]);
  channel.close();
});
