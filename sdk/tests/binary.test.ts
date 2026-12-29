import { afterEach, test } from "node:test";
import assert from "node:assert/strict";
import {
  BINARY_FRAME_HEADER_SIZE,
  BINARY_FRAME_MAGIC,
  BINARY_FRAME_VERSION,
  BloodyRpcErrorCode,
  decodeBinaryFrame,
  decodeBinaryFrameHeader,
  encodeBinaryFrame,
  encodeBinaryFrameHeader,
  invokeBinary,
} from "../src/index.ts";
import {
  expectRpcError,
  expectSyncRpcError,
  installFetch,
  installWindow,
  removeWindow,
} from "./helpers.ts";

const restorers: (() => void)[] = [];

afterEach(() => {
  removeWindow();
  while (restorers.length > 0) {
    const restore = restorers.pop();
    if (restore !== undefined) {
      restore();
    }
  }
});

function useFetch(fetchImpl: (input: string, init?: RequestInit) => Promise<Response>): void {
  restorers.push(installFetch(fetchImpl));
}

function binaryBody(frame: Uint8Array): ArrayBuffer {
  const copy = new Uint8Array(frame.byteLength);
  copy.set(frame);
  return copy.buffer;
}

test("binary header encodes little-endian 16-byte fields", () => {
  const headerBytes = encodeBinaryFrameHeader({
    reqId: 0x01020304,
    payloadLen: 0x05060708,
    flags: 0x0a0b,
  });
  assert.equal(headerBytes.byteLength, BINARY_FRAME_HEADER_SIZE);
  assert.equal(headerBytes.byteLength, 16);
  const view = new DataView(headerBytes.buffer, headerBytes.byteOffset, headerBytes.byteLength);
  assert.equal(view.getUint32(0, true), BINARY_FRAME_MAGIC);
  assert.equal(view.getUint32(0, true), 0x42574249);
  assert.equal(view.getUint16(4, true), BINARY_FRAME_VERSION);
  assert.equal(view.getUint16(4, true), 1);
  assert.equal(view.getUint16(6, true), 0x0a0b);
  assert.equal(view.getUint32(8, true), 0x01020304);
  assert.equal(view.getUint32(12, true), 0x05060708);
  assert.equal(view.getUint8(0), 0x49);
  assert.equal(view.getUint8(1), 0x42);
  assert.equal(view.getUint8(2), 0x57);
  assert.equal(view.getUint8(3), 0x42);
  const decoded = decodeBinaryFrameHeader(headerBytes);
  assert.deepEqual(decoded, {
    magic: BINARY_FRAME_MAGIC,
    version: BINARY_FRAME_VERSION,
    flags: 0x0a0b,
    reqId: 0x01020304,
    payloadLen: 0x05060708,
  });
});

test("binary header flags default to zero and full frame round-trips", () => {
  const headerOnly = encodeBinaryFrameHeader({ reqId: 7, payloadLen: 0 });
  assert.equal(decodeBinaryFrameHeader(headerOnly).flags, 0);
  const payload = new Uint8Array([1, 2, 3, 250]);
  const frameBytes = encodeBinaryFrame({ reqId: 99, payload, flags: 3 });
  assert.equal(frameBytes.byteLength, 16 + payload.byteLength);
  const frame = decodeBinaryFrame(frameBytes);
  assert.equal(frame.header.reqId, 99);
  assert.equal(frame.header.flags, 3);
  assert.equal(frame.header.payloadLen, payload.byteLength);
  assert.deepEqual([...frame.payload], [1, 2, 3, 250]);
  assert.notEqual(frame.payload, payload);
});

test("binary codec rejects malformed input and unsafe numbers", () => {
  expectSyncRpcError(
    () => encodeBinaryFrameHeader({ reqId: -1, payloadLen: 0 }),
    BloodyRpcErrorCode.InvalidParams,
  );
  expectSyncRpcError(
    () => encodeBinaryFrameHeader({ reqId: 1.5, payloadLen: 0 }),
    BloodyRpcErrorCode.InvalidParams,
  );
  expectSyncRpcError(
    () => encodeBinaryFrameHeader({ reqId: 0x100000000, payloadLen: 0 }),
    BloodyRpcErrorCode.InvalidParams,
  );
  expectSyncRpcError(
    () => encodeBinaryFrameHeader({ reqId: 1, payloadLen: 0, flags: 0x10000 }),
    BloodyRpcErrorCode.InvalidParams,
  );
  expectSyncRpcError(
    () => encodeBinaryFrameHeader({ reqId: 1, payloadLen: 0, magic: 1 }),
    BloodyRpcErrorCode.InvalidParams,
  );
  expectSyncRpcError(
    () => encodeBinaryFrameHeader({ reqId: 1, payloadLen: 0, version: 2 }),
    BloodyRpcErrorCode.InvalidParams,
  );
  expectSyncRpcError(
    () => encodeBinaryFrame({ reqId: 1, payload: "nope" as unknown as Uint8Array }),
    BloodyRpcErrorCode.InvalidParams,
  );
  expectSyncRpcError(
    () => decodeBinaryFrameHeader(new Uint8Array(15)),
    BloodyRpcErrorCode.ProtocolError,
  );
  const badMagic = encodeBinaryFrameHeader({ reqId: 1, payloadLen: 0 });
  badMagic[0] = 0;
  expectSyncRpcError(
    () => decodeBinaryFrameHeader(badMagic),
    BloodyRpcErrorCode.ProtocolError,
  );
  const badVersion = encodeBinaryFrameHeader({ reqId: 1, payloadLen: 0 });
  new DataView(badVersion.buffer, badVersion.byteOffset, badVersion.byteLength).setUint16(4, 2, true);
  expectSyncRpcError(
    () => decodeBinaryFrameHeader(badVersion),
    BloodyRpcErrorCode.ProtocolError,
  );
  const truncated = encodeBinaryFrameHeader({ reqId: 1, payloadLen: 10 });
  expectSyncRpcError(
    () => decodeBinaryFrame(truncated),
    BloodyRpcErrorCode.ProtocolError,
  );
  const withTrailing = new Uint8Array(17);
  withTrailing.set(encodeBinaryFrameHeader({ reqId: 1, payloadLen: 0 }), 0);
  expectSyncRpcError(
    () => decodeBinaryFrame(withTrailing),
    BloodyRpcErrorCode.ProtocolError,
  );
});

test("invokeBinary posts a framed request and decodes framed response", async () => {
  installWindow({ location: { href: "http://127.0.0.1:4000/index.html" } });
  const responsePayload = new Uint8Array([9, 8, 7]);
  let seenUrl = "";
  let seenInit: RequestInit | undefined;
  let seenRequestFrame: Uint8Array | undefined;
  useFetch(async (input, init) => {
    seenUrl = input;
    seenInit = init;
    const body = init?.body;
    assert.ok(body instanceof Uint8Array);
    seenRequestFrame = body;
    const request = decodeBinaryFrame(body);
    const responseFrame = encodeBinaryFrame({
      reqId: request.header.reqId,
      payload: responsePayload,
    });
    return new Response(binaryBody(responseFrame), { status: 200 });
  });
  const input = new Uint8Array([4, 5, 6]);
  const result = await invokeBinary("echo/data", input);
  assert.deepEqual([...result], [9, 8, 7]);
  assert.equal(seenUrl, "http://127.0.0.1:4000/__bw_bin/echo%2Fdata");
  assert.equal(seenInit?.method, "POST");
  assert.ok(seenRequestFrame !== undefined);
  const decodedRequest = decodeBinaryFrame(seenRequestFrame);
  assert.equal(decodedRequest.header.version, 1);
  assert.equal(decodedRequest.header.payloadLen, 3);
  assert.deepEqual([...decodedRequest.payload], [4, 5, 6]);
});

test("invokeBinary resolves custom scheme endpoint and accepts zero reqId response", async () => {
  installWindow({ location: { href: "bloody://localhost/index.html" } });
  let seenUrl = "";
  useFetch(async (input) => {
    seenUrl = input;
    const responseFrame = encodeBinaryFrame({ reqId: 0, payload: new Uint8Array([1]) });
    return new Response(binaryBody(responseFrame), { status: 200 });
  });
  const result = await invokeBinary("ping", new Uint8Array([0]));
  assert.equal(seenUrl, "bloody://localhost/__bw_bin/ping");
  assert.deepEqual([...result], [1]);
});

test("invokeBinary maps HTTP, protocol, timeout, and abort failures", async () => {
  useFetch(async () => new Response("denied", { status: 403 }));
  await expectRpcError(
    invokeBinary("denied", new Uint8Array([1])),
    BloodyRpcErrorCode.PermissionDenied,
  );
  useFetch(async () => new Response("oops", { status: 500 }));
  await expectRpcError(
    invokeBinary("oops", new Uint8Array([1])),
    BloodyRpcErrorCode.BinaryTransportFailed,
  );
  useFetch(async () => new Response(new Uint8Array(16), { status: 200 }));
  await expectRpcError(
    invokeBinary("bad-magic", new Uint8Array([1])),
    BloodyRpcErrorCode.ProtocolError,
  );
  useFetch(async (input, init) => {
    const body = init?.body;
    assert.ok(body instanceof Uint8Array);
    const request = decodeBinaryFrame(body);
    const wrongId = encodeBinaryFrame({ reqId: request.header.reqId + 100, payload: new Uint8Array([1]) });
    void input;
    return new Response(binaryBody(wrongId), { status: 200 });
  });
  await expectRpcError(
    invokeBinary("wrong-id", new Uint8Array([1])),
    BloodyRpcErrorCode.ProtocolError,
  );
  useFetch(() => new Promise<Response>(() => undefined));
  await expectRpcError(
    invokeBinary("slow", new Uint8Array([1]), { timeoutMs: 15 }),
    BloodyRpcErrorCode.RequestTimeout,
  );
  const controller = new AbortController();
  const aborted = invokeBinary("abort-me", new Uint8Array([1]), {
    timeoutMs: 1000,
    signal: controller.signal,
  });
  controller.abort();
  await expectRpcError(aborted, BloodyRpcErrorCode.RequestAborted);
});

test("invokeBinary validates command, bytes, options, and missing fetch", async () => {
  await expectRpcError(
    invokeBinary("", new Uint8Array([1])),
    BloodyRpcErrorCode.InvalidRequest,
  );
  await expectRpcError(
    invokeBinary("ping", "nope" as unknown as Uint8Array),
    BloodyRpcErrorCode.InvalidParams,
  );
  await expectRpcError(
    invokeBinary("ping", new Uint8Array([1]), { timeoutMs: -5 }),
    BloodyRpcErrorCode.InvalidRequest,
  );
  const original = Object.getOwnPropertyDescriptor(globalThis, "fetch");
  Object.defineProperty(globalThis, "fetch", {
    value: undefined,
    configurable: true,
    writable: true,
  });
  try {
    await expectRpcError(
      invokeBinary("ping", new Uint8Array([1])),
      BloodyRpcErrorCode.TransportUnavailable,
    );
  } finally {
    if (original !== undefined) {
      Object.defineProperty(globalThis, "fetch", original);
    }
  }
});
