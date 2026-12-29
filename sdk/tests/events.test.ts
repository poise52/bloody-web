import { afterEach, test } from "node:test";
import assert from "node:assert/strict";
import { listen } from "../src/index.ts";
import { installWindow, removeWindow } from "./helpers.ts";

afterEach(() => {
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
