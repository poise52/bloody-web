import { afterEach, test } from "node:test";
import assert from "node:assert/strict";
import { clearMocks, emit, emitTo, listen, mockIPC, once } from "../src/index.ts";
import { installWindow, removeWindow } from "./helpers.ts";

afterEach(() => {
  clearMocks();
  removeWindow();
});

function getEmitter(windowObject: Record<string, unknown>): (...args: unknown[]) => void {
  const emitter = windowObject.__BLOODY_EMIT__;
  assert.equal(typeof emitter, "function");
  return emitter as (...args: unknown[]) => void;
}

test("listen validates arguments and is safe without a window", () => {
  assert.throws(() => listen("", () => undefined), TypeError);
  assert.throws(() => listen("tick", null as unknown as () => void), TypeError);
  const unsub = listen("tick", () => undefined);
  assert.equal(typeof unsub, "function");
  unsub();
  unsub();
});

test("listen dispatches positional, object, and JSON string events", () => {
  const windowObject: Record<string, unknown> = {};
  installWindow(windowObject);
  const received: unknown[] = [];
  const unsub = listen<unknown>("tick", (payload) => received.push(payload));
  const emit = getEmitter(windowObject);
  emit("tick", { n: 1 });
  emit({ topic: "tick", payload: { n: 2 } });
  emit(JSON.stringify({ event: "tick", payload: { n: 3 } }));
  emit(["tick", { n: 4 }]);
  assert.equal(received.length, 4);
  assert.deepEqual(received, [{ n: 1 }, { n: 2 }, { n: 3 }, { n: 4 }]);
  unsub();
  emit("tick", { n: 5 });
  assert.equal(received.length, 4);
});

test("listen isolates throwing listeners and preserves prior emitters", () => {
  const priorCalls: unknown[] = [];
  const windowObject: Record<string, unknown> = {
    __BLOODY_EMIT__: (...args: unknown[]) => {
      priorCalls.push(args);
    },
  };
  installWindow(windowObject);
  const seen: number[] = [];
  const unsubBad = listen<number>("signal", () => {
    throw new Error("listener boom");
  });
  const unsubGood = listen<number>("signal", (value) => seen.push(value));
  const unsubOther = listen<number>("other", (value) => seen.push(value));
  const emit = getEmitter(windowObject);
  emit("signal", 7);
  assert.deepEqual(seen, [7]);
  assert.equal(priorCalls.length, 1);
  unsubBad();
  unsubGood();
  unsubOther();
});

test("once delivers only the first event and can be cancelled", () => {
  const windowObject: Record<string, unknown> = {};
  installWindow(windowObject);
  const seen: unknown[] = [];
  once<{ n: number }>("pulse", (payload) => seen.push(payload));
  const emitBridge = getEmitter(windowObject);
  emitBridge("pulse", { n: 1 });
  emitBridge("pulse", { n: 2 });
  assert.deepEqual(seen, [{ n: 1 }]);
  assert.throws(() => once("pulse", null as unknown as () => void), TypeError);
  const cancelled: number[] = [];
  const cancel = once<number>("other", (value) => cancelled.push(value));
  cancel();
  emitBridge("other", 5);
  assert.deepEqual(cancelled, []);
});

test("emit and emitTo dispatch locally without native transport", async () => {
  const windowObject: Record<string, unknown> = { __BLOODY_WINDOW_LABEL__: "main" };
  installWindow(windowObject);
  const seen: unknown[] = [];
  const unsub = listen<unknown>("tick", (payload) => seen.push(payload));
  await emit("tick", { n: 1 });
  await emitTo("main", "tick", { n: 2 });
  await emitTo("other", "tick", { n: 3 });
  assert.deepEqual(seen, [{ n: 1 }, { n: 2 }]);
  unsub();
  await emit("tick", { n: 4 });
  assert.equal(seen.length, 2);
});

test("emit and emitTo route through native event commands", async () => {
  const calls: { cmd: string; args: Record<string, unknown> }[] = [];
  mockIPC((cmd, args) => {
    calls.push({ cmd, args });
    return null;
  });
  await emit("tick", { n: 2 });
  await emitTo("settings", "tick", 5);
  assert.deepEqual(calls, [
    { cmd: "event.emit", args: { event: "tick", payload: { n: 2 } } },
    { cmd: "event.emitTo", args: { target: "settings", event: "tick", payload: 5 } },
  ]);
});

test("emit and emitTo validate event names and labels", async () => {
  await assert.rejects(emit(""), TypeError);
  await assert.rejects(emit("bad\u0000event", 1), TypeError);
  await assert.rejects(emitTo("", "tick", 1), TypeError);
  await assert.rejects(emitTo("bad\u0001label", "tick", 1), TypeError);
  await assert.rejects(emitTo("main", "", 1), TypeError);
});
