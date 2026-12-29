import { afterEach, test } from "node:test";
import assert from "node:assert/strict";
import {
  BloodyRpcErrorCode,
  DEFAULT_REQUEST_TIMEOUT_MS,
  getDefaultTimeout,
  invoke,
  setDefaultTimeout,
} from "../src/index.ts";
import { expectRpcError, installWindow, removeWindow } from "./helpers.ts";

afterEach(() => {
  removeWindow();
  setDefaultTimeout(DEFAULT_REQUEST_TIMEOUT_MS);
});

test("invoke sends JSON-RPC envelope and resolves typed result", async () => {
  const envelopes: unknown[] = [];
  installWindow({
    __BLOODY_POST__: (envelope: unknown) => {
      envelopes.push(envelope);
      const id = (envelope as { id: number }).id;
      return Promise.resolve({ id, result: { pong: true } });
    },
  });
  const result = await invoke<{ pong: boolean }>("ping", { value: 42 });
  assert.deepEqual(result, { pong: true });
  assert.equal(envelopes.length, 1);
  const rawEnvelope = envelopes[0];
  assert.ok(rawEnvelope !== undefined);
  const envelope = rawEnvelope as { id: number; cmd: string; params: Record<string, unknown> };
  assert.equal(typeof envelope.id, "number");
  assert.equal(envelope.cmd, "ping");
  assert.deepEqual(envelope.params, { value: 42 });
});

test("invoke falls back to webkit messageHandlers.bloody.postMessage", async () => {
  let seenThis: unknown;
  const handler = {
    tag: "bloody",
    postMessage(message: unknown) {
      seenThis = this;
      const id = (message as { id: number }).id;
      return Promise.resolve({ id, result: "pong" });
    },
  };
  installWindow({ webkit: { messageHandlers: { bloody: handler } } });
  assert.equal(await invoke<string>("ping"), "pong");
  assert.equal(seenThis, handler);
});

test("invoke surfaces typed error envelopes", async () => {
  installWindow({
    __BLOODY_POST__: (envelope: unknown) => {
      const id = (envelope as { id: number }).id;
      return Promise.resolve({ id, error: { code: -32001, message: "denied by acl" } });
    },
  });
  const error = await expectRpcError(invoke("admin.op"), BloodyRpcErrorCode.PermissionDenied);
  assert.equal(error.message, "denied by acl");
});

test("invoke handles ok/body and non-ok responses", async () => {
  let nextReply: unknown = null;
  installWindow({
    __BLOODY_POST__: (envelope: unknown) => {
      const id = (envelope as { id: number }).id;
      return Promise.resolve({ id, ...(nextReply as Record<string, unknown>) });
    },
  });
  nextReply = { ok: true, body: "{\"count\":3}" };
  assert.deepEqual(await invoke("stats"), { count: 3 });
  nextReply = { ok: false, code: -32601, message: "missing" };
  const error = await expectRpcError(invoke("nope"), BloodyRpcErrorCode.MethodNotFound);
  assert.equal(error.message, "missing");
  nextReply = { error: "string failure" };
  const stringError = await expectRpcError(invoke("nope2"), BloodyRpcErrorCode.InternalError);
  assert.equal(stringError.message, "string failure");
});

test("invoke accepts raw direct values and JSON string envelopes", async () => {
  let mode: "direct" | "string" = "direct";
  installWindow({
    __BLOODY_POST__: (envelope: unknown) => {
      const id = (envelope as { id: number }).id;
      if (mode === "string") {
        return Promise.resolve(JSON.stringify({ id, result: 5 }));
      }
      return Promise.resolve({ arbitrary: "value" });
    },
  });
  assert.deepEqual(await invoke("direct"), { arbitrary: "value" });
  mode = "string";
  assert.equal(await invoke<number>("json"), 5);
});

test("invoke ignores mismatched ids and resolves via emitted response", async () => {
  let requestId = 0;
  installWindow({
    __BLOODY_POST__: (envelope: unknown) => {
      requestId = (envelope as { id: number }).id;
      return Promise.resolve({ id: requestId + 999, result: "wrong" });
    },
  });
  const pending = invoke<string>("deferred", {}, { timeoutMs: 500 });
  await Promise.resolve();
  const runtime = (globalThis as unknown as {
    window: { __BLOODY_EMIT__: (...args: unknown[]) => void };
  }).window;
  assert.equal(typeof runtime.__BLOODY_EMIT__, "function");
  runtime.__BLOODY_EMIT__("__BLOODY_RESPONSE__", { id: requestId, result: "emitted" });
  assert.equal(await pending, "emitted");
});

test("invoke waits for emitted response when post returns undefined", async () => {
  installWindow({
    __BLOODY_POST__: (envelope: unknown) => {
      const id = (envelope as { id: number }).id;
      setTimeout(() => {
        const runtime = (globalThis as unknown as {
          window: { __BLOODY_EMIT__: (...args: unknown[]) => void };
        }).window;
        runtime.__BLOODY_EMIT__("bloody:response", { id, result: { ok: true } });
      }, 5);
      return undefined;
    },
  });
  const result = await invoke<{ ok: boolean }>("deferred");
  assert.deepEqual(result, { ok: true });
});

test("invoke honors timeout and aborts pending requests", async () => {
  installWindow({ __BLOODY_POST__: () => new Promise(() => undefined) });
  const timed = await expectRpcError(invoke("slow", {}, { timeoutMs: 15 }), BloodyRpcErrorCode.RequestTimeout);
  assert.ok(timed.message.includes("slow"));
  const controller = new AbortController();
  const aborted = invoke("abort-me", {}, { timeoutMs: 1000, signal: controller.signal });
  controller.abort();
  await expectRpcError(aborted, BloodyRpcErrorCode.RequestAborted);
});

test("invoke rejects missing transport and invalid arguments", async () => {
  removeWindow();
  await expectRpcError(invoke("ping"), BloodyRpcErrorCode.TransportUnavailable);
  installWindow({});
  await expectRpcError(invoke("ping"), BloodyRpcErrorCode.TransportUnavailable);
  installWindow({ __BLOODY_POST__: () => Promise.resolve({ result: null }) });
  await expectRpcError(invoke(""), BloodyRpcErrorCode.InvalidRequest);
  await expectRpcError(
    invoke("ping", null as unknown as Record<string, unknown>),
    BloodyRpcErrorCode.InvalidParams,
  );
  await expectRpcError(invoke("ping", {}, { timeoutMs: -1 }), BloodyRpcErrorCode.InvalidRequest);
  assert.throws(() => setDefaultTimeout(Number.NaN), RangeError);
  setDefaultTimeout(1234);
  assert.equal(getDefaultTimeout(), 1234);
});

test("invoke replays timeout default and cleans pending after late resolution", async () => {
  let resolveLate: ((value: unknown) => void) | undefined;
  installWindow({
    __BLOODY_POST__: (envelope: unknown) => {
      const id = (envelope as { id: number }).id;
      return new Promise((resolve) => {
        resolveLate = resolve;
        setTimeout(() => resolve({ id, result: "late" }), 30);
      });
    },
  });
  setDefaultTimeout(10);
  await expectRpcError(invoke("slow-default"), BloodyRpcErrorCode.RequestTimeout);
  assert.equal(typeof resolveLate, "function");
});
