/**
 * Binary fast-path frame codec and transport for bloody-web.
 * Header is 16 little-endian bytes: magic u32, version u16, flags u16, reqId u32, payloadLen u32.
 */

import {
  BloodyRpcError,
  BloodyRpcErrorCode,
  getRuntimeWindow,
  nextRequestId,
  resolveRequestTimeoutMs,
  validateCommandName,
  type BloodyRuntimeWindow,
  type InvokeOptions,
} from "./ipc.ts";

export const BINARY_FRAME_HEADER_SIZE = 16;
export const BINARY_FRAME_MAGIC = 0x42574249;
export const BINARY_FRAME_VERSION = 1;
const BINARY_IPC_PATH_PREFIX = "/__bw_bin/";

export interface BinaryFrameHeader {
  readonly magic: number;
  readonly version: number;
  readonly flags: number;
  readonly reqId: number;
  readonly payloadLen: number;
}

export interface BinaryFrameHeaderFields {
  readonly reqId: number;
  readonly payloadLen: number;
  readonly flags?: number | undefined;
  readonly magic?: number | undefined;
  readonly version?: number | undefined;
}

export interface BinaryFrameInput {
  readonly reqId: number;
  readonly payload: Uint8Array;
  readonly flags?: number | undefined;
}

export interface BinaryFrame {
  readonly header: BinaryFrameHeader;
  readonly payload: Uint8Array;
}

type FetchLike = (input: string, init?: RequestInit) => Promise<Response>;

function assertUnsignedInteger(value: unknown, max: number, field: string): asserts value is number {
  if (typeof value !== "number" || !Number.isInteger(value) || value < 0 || value > max) {
    throw new BloodyRpcError(
      BloodyRpcErrorCode.InvalidParams,
      `binary frame ${field} must be an unsigned integer within range`,
    );
  }
}

function assertAbortSignal(signal: unknown): asserts signal is AbortSignal | undefined {
  if (signal === undefined) {
    return;
  }
  if (
    typeof signal !== "object" ||
    signal === null ||
    typeof (signal as AbortSignal).aborted !== "boolean" ||
    typeof (signal as AbortSignal).addEventListener !== "function" ||
    typeof (signal as AbortSignal).removeEventListener !== "function"
  ) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidRequest, "signal must be an AbortSignal");
  }
}

export function encodeBinaryFrameHeader(fields: BinaryFrameHeaderFields): Uint8Array {
  if (typeof fields !== "object" || fields === null) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "binary frame header fields must be an object");
  }
  const magic = fields.magic ?? BINARY_FRAME_MAGIC;
  if (magic !== BINARY_FRAME_MAGIC) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "binary frame magic must be 0x42574249");
  }
  const version = fields.version ?? BINARY_FRAME_VERSION;
  if (version !== BINARY_FRAME_VERSION) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "binary frame version must be 1");
  }
  const flags = fields.flags ?? 0;
  assertUnsignedInteger(flags, 0xffff, "flags");
  assertUnsignedInteger(fields.reqId, 0xffffffff, "reqId");
  assertUnsignedInteger(fields.payloadLen, 0xffffffff, "payloadLen");
  const out = new Uint8Array(BINARY_FRAME_HEADER_SIZE);
  const view = new DataView(out.buffer);
  view.setUint32(0, BINARY_FRAME_MAGIC, true);
  view.setUint16(4, BINARY_FRAME_VERSION, true);
  view.setUint16(6, flags, true);
  view.setUint32(8, fields.reqId, true);
  view.setUint32(12, fields.payloadLen, true);
  return out;
}

export function decodeBinaryFrameHeader(bytes: Uint8Array): BinaryFrameHeader {
  if (!(bytes instanceof Uint8Array)) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "binary frame bytes must be a Uint8Array");
  }
  if (bytes.byteLength < BINARY_FRAME_HEADER_SIZE) {
    throw new BloodyRpcError(
      BloodyRpcErrorCode.ProtocolError,
      `binary frame header truncated: expected ${BINARY_FRAME_HEADER_SIZE} bytes`,
    );
  }
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const magic = view.getUint32(0, true);
  if (magic !== BINARY_FRAME_MAGIC) {
    throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, "binary frame magic mismatch");
  }
  const version = view.getUint16(4, true);
  if (version !== BINARY_FRAME_VERSION) {
    throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, `unsupported binary frame version: ${version}`);
  }
  const flags = view.getUint16(6, true);
  const reqId = view.getUint32(8, true);
  const payloadLen = view.getUint32(12, true);
  return { magic, version, flags, reqId, payloadLen };
}

export function encodeBinaryFrame(input: BinaryFrameInput): Uint8Array {
  if (typeof input !== "object" || input === null) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "binary frame input must be an object");
  }
  if (!(input.payload instanceof Uint8Array)) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "binary frame payload must be a Uint8Array");
  }
  const payloadLen = input.payload.byteLength;
  const header = encodeBinaryFrameHeader({
    reqId: input.reqId,
    payloadLen,
    ...(input.flags === undefined ? {} : { flags: input.flags }),
  });
  const frame = new Uint8Array(BINARY_FRAME_HEADER_SIZE + payloadLen);
  frame.set(header, 0);
  frame.set(input.payload, BINARY_FRAME_HEADER_SIZE);
  return frame;
}

export function decodeBinaryFrame(bytes: Uint8Array): BinaryFrame {
  const header = decodeBinaryFrameHeader(bytes);
  const expectedTotal = BINARY_FRAME_HEADER_SIZE + header.payloadLen;
  if (bytes.byteLength < expectedTotal) {
    throw new BloodyRpcError(
      BloodyRpcErrorCode.ProtocolError,
      `binary frame truncated: expected ${expectedTotal} bytes`,
    );
  }
  if (bytes.byteLength !== expectedTotal) {
    throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, "binary frame contains trailing bytes");
  }
  const payload = bytes.slice(BINARY_FRAME_HEADER_SIZE, expectedTotal);
  return { header, payload };
}

function resolveFetch(runtime: BloodyRuntimeWindow | undefined): FetchLike | undefined {
  const runtimeFetch = runtime?.fetch;
  if (typeof runtimeFetch === "function") {
    return runtimeFetch.bind(runtime);
  }
  const globalFetch = (globalThis as unknown as { fetch?: unknown }).fetch;
  if (typeof globalFetch === "function") {
    return (globalFetch as FetchLike).bind(globalThis);
  }
  return undefined;
}

function resolveLocationHref(runtime: BloodyRuntimeWindow | undefined): string | undefined {
  const runtimeHref = runtime?.location?.href;
  if (typeof runtimeHref === "string" && runtimeHref.length > 0) {
    return runtimeHref;
  }
  const globalLocation = (globalThis as unknown as { location?: { href?: unknown } }).location;
  if (globalLocation !== undefined && typeof globalLocation.href === "string" && globalLocation.href.length > 0) {
    return globalLocation.href;
  }
  return undefined;
}

function binaryEndpoint(cmd: string, runtime: BloodyRuntimeWindow | undefined): string {
  const encoded = encodeURIComponent(cmd);
  const href = resolveLocationHref(runtime);
  if (href !== undefined) {
    try {
      const base = new URL(href);
      if (base.protocol === "bloody:") {
        return `bloody://${base.host.length > 0 ? base.host : "localhost"}${BINARY_IPC_PATH_PREFIX}${encoded}`;
      }
      if (base.protocol === "http:" || base.protocol === "https:") {
        return `${base.origin}${BINARY_IPC_PATH_PREFIX}${encoded}`;
      }
    } catch {
      void 0;
    }
  }
  return `bloody://localhost${BINARY_IPC_PATH_PREFIX}${encoded}`;
}

function mapHttpFailure(status: number, cmd: string): BloodyRpcError {
  if (status === 403) {
    return new BloodyRpcError(BloodyRpcErrorCode.PermissionDenied, `binary IPC denied for ${cmd}`);
  }
  return new BloodyRpcError(
    BloodyRpcErrorCode.BinaryTransportFailed,
    `binary IPC request failed with HTTP ${status}: ${cmd}`,
  );
}

export async function invokeBinary(
  cmd: string,
  bytes: Uint8Array,
  options: InvokeOptions = {},
): Promise<Uint8Array> {
  validateCommandName(cmd);
  if (!(bytes instanceof Uint8Array)) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "invokeBinary bytes must be a Uint8Array");
  }
  if (typeof options !== "object" || options === null || Array.isArray(options)) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidRequest, "invokeBinary options must be an object");
  }
  assertAbortSignal(options.signal);
  const timeoutMs = resolveRequestTimeoutMs(options);
  const runtime = getRuntimeWindow();
  const fetchFn = resolveFetch(runtime);
  if (fetchFn === undefined) {
    throw new BloodyRpcError(BloodyRpcErrorCode.TransportUnavailable, "bloody-web fetch transport is not available");
  }
  const externalSignal = options.signal;
  if (externalSignal !== undefined && externalSignal.aborted) {
    throw new BloodyRpcError(BloodyRpcErrorCode.RequestAborted, `binary IPC request aborted: ${cmd}`);
  }
  const reqId = nextRequestId();
  const frame = encodeBinaryFrame({ reqId, payload: bytes });
  const endpoint = binaryEndpoint(cmd, runtime);
  const controller = new AbortController();
  let timedOut = false;
  let rejectGuard: ((error: BloodyRpcError) => void) | undefined;
  const guard = new Promise<never>((_resolve, reject) => {
    rejectGuard = reject;
  });
  let timer: ReturnType<typeof setTimeout> | undefined;
  const abortExternal = (): void => {
    controller.abort();
    if (rejectGuard !== undefined) {
      rejectGuard(new BloodyRpcError(BloodyRpcErrorCode.RequestAborted, `binary IPC request aborted: ${cmd}`));
    }
  };
  if (externalSignal !== undefined) {
    externalSignal.addEventListener("abort", abortExternal, { once: true });
  }
  if (timeoutMs > 0) {
    timer = setTimeout(() => {
      timedOut = true;
      controller.abort();
      if (rejectGuard !== undefined) {
        rejectGuard(
          new BloodyRpcError(
            BloodyRpcErrorCode.RequestTimeout,
            `binary IPC request timed out after ${timeoutMs}ms: ${cmd}`,
          ),
        );
      }
    }, timeoutMs);
  }
  try {
    const fetchPromise = Promise.resolve().then(() =>
      fetchFn(endpoint, {
        method: "POST",
        headers: { "Content-Type": "application/octet-stream" },
        body: frame as unknown as BodyInit,
        signal: controller.signal,
      }),
    );
    const response = await Promise.race([fetchPromise, guard]);
    if (!response.ok) {
      throw mapHttpFailure(response.status, cmd);
    }
    const buffer = await Promise.race([response.arrayBuffer(), guard]);
    const decoded = decodeBinaryFrame(new Uint8Array(buffer));
    if (decoded.header.reqId !== reqId && decoded.header.reqId !== 0) {
      throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, "binary response reqId mismatch");
    }
    return decoded.payload.slice();
  } catch (error) {
    if (error instanceof BloodyRpcError) {
      throw error;
    }
    if (timedOut) {
      throw new BloodyRpcError(
        BloodyRpcErrorCode.RequestTimeout,
        `binary IPC request timed out after ${timeoutMs}ms: ${cmd}`,
      );
    }
    if (externalSignal !== undefined && externalSignal.aborted) {
      throw new BloodyRpcError(BloodyRpcErrorCode.RequestAborted, `binary IPC request aborted: ${cmd}`);
    }
    const detail = error instanceof Error && error.message.length > 0 ? error.message : "unknown transport failure";
    throw new BloodyRpcError(
      BloodyRpcErrorCode.BinaryTransportFailed,
      `binary IPC request failed for ${cmd}: ${detail}`,
    );
  } finally {
    if (timer !== undefined) {
      clearTimeout(timer);
    }
    if (externalSignal !== undefined) {
      externalSignal.removeEventListener("abort", abortExternal);
    }
  }
}
