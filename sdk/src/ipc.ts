/**
 * JSON-RPC control lane client for bloody-web (`{ id, cmd, params }` envelopes).
 * Supports native POST bridges, promise replies, timeout, abort, and typed errors.
 */

import { ensureEventBridge, listen } from "./events.ts";

export const BloodyRpcErrorCode = {
  ParseError: -32700,
  InvalidRequest: -32600,
  MethodNotFound: -32601,
  InvalidParams: -32602,
  InternalError: -32603,
  PermissionDenied: -32001,
  TransportUnavailable: -32010,
  RequestTimeout: -32011,
  RequestAborted: -32012,
  ProtocolError: -32013,
  BinaryTransportFailed: -32014,
} as const;

export type BloodyRpcErrorCode = (typeof BloodyRpcErrorCode)[keyof typeof BloodyRpcErrorCode];

export class BloodyRpcError extends Error {
  readonly code: number;
  readonly data: unknown;

  constructor(code: number, message: string, data?: unknown) {
    super(message);
    this.name = "BloodyRpcError";
    this.code = code;
    this.data = data;
  }
}

export function isBloodyRpcError(value: unknown): value is BloodyRpcError {
  return value instanceof BloodyRpcError;
}

export interface BloodyRequestEnvelope {
  readonly id: number;
  readonly cmd: string;
  readonly params: Record<string, unknown>;
}

export interface InvokeOptions {
  readonly timeoutMs?: number | undefined;
  readonly timeout?: number | undefined;
  readonly signal?: AbortSignal | undefined;
}

export interface BloodyNativeWindowBridge {
  setTitle?: ((title: string) => unknown) | undefined;
  set_title?: ((title: string) => unknown) | undefined;
  close?: (() => unknown) | undefined;
  focus?: (() => unknown) | undefined;
}

export interface BloodyRuntimeWindow {
  __BLOODY_POST__?: ((envelope: BloodyRequestEnvelope) => unknown) | undefined;
  __BLOODY_EMIT__?: unknown;
  __BLOODY_WINDOW__?: unknown;
  webkit?: {
    messageHandlers?: {
      bloody?: {
        postMessage?: ((message: unknown) => unknown) | undefined;
      } | undefined;
    } | undefined;
  } | undefined;
  location?: { href?: string | undefined } | undefined;
  fetch?: ((input: string, init?: RequestInit) => Promise<Response>) | undefined;
  document?: { title?: string | undefined } | undefined;
  close?: (() => void) | undefined;
  focus?: (() => void) | undefined;
}

export const DEFAULT_REQUEST_TIMEOUT_MS = 30_000;

let defaultTimeoutMs = DEFAULT_REQUEST_TIMEOUT_MS;
let requestIdCounter = 1;
let responseBridgeInstalled = false;

type Transport = (envelope: BloodyRequestEnvelope) => unknown;

interface PendingRequest {
  handleResponse(raw: unknown, allowUndefinedResult: boolean): void;
}

type InterpretedResponse =
  | { readonly kind: "ok"; readonly value: unknown }
  | { readonly kind: "error"; readonly error: BloodyRpcError }
  | { readonly kind: "pending" };

const pendingRequests = new Map<number, PendingRequest>();
const RESPONSE_EVENT_NAMES = ["__BLOODY_RESPONSE__", "__bloody_response__", "bloody:response"] as const;

function isRecord(value: unknown): value is Record<string, unknown> {
  return typeof value === "object" && value !== null && !Array.isArray(value);
}

function isPromiseLike(value: unknown): value is PromiseLike<unknown> {
  return (
    (typeof value === "object" || typeof value === "function") &&
    value !== null &&
    typeof (value as { then?: unknown }).then === "function"
  );
}

export function getRuntimeWindow(): BloodyRuntimeWindow | undefined {
  const globalObject = globalThis as unknown as { window?: unknown } & Partial<BloodyRuntimeWindow>;
  const candidate = globalObject.window;
  if (candidate !== undefined && candidate !== null && (typeof candidate === "object" || typeof candidate === "function")) {
    return candidate as BloodyRuntimeWindow;
  }
  if (
    typeof globalObject.__BLOODY_POST__ === "function" ||
    typeof globalObject.webkit?.messageHandlers?.bloody?.postMessage === "function" ||
    (typeof globalObject.__BLOODY_WINDOW__ === "object" && globalObject.__BLOODY_WINDOW__ !== null)
  ) {
    return globalObject as BloodyRuntimeWindow;
  }
  return undefined;
}

export function nextRequestId(): number {
  const id = requestIdCounter;
  requestIdCounter = id >= 0xffffffff ? 1 : id + 1;
  return id;
}

export function validateCommandName(cmd: unknown): asserts cmd is string {
  if (typeof cmd !== "string" || cmd.trim().length === 0 || /[\u0000-\u001f\u007f]/.test(cmd)) {
    throw new BloodyRpcError(
      BloodyRpcErrorCode.InvalidRequest,
      "IPC command must be a non-empty string without control characters",
    );
  }
}

export function resolveRequestTimeoutMs(options: InvokeOptions): number {
  const value = options.timeoutMs ?? options.timeout;
  if (value === undefined) {
    return defaultTimeoutMs;
  }
  if (typeof value !== "number" || !Number.isFinite(value) || value < 0) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidRequest, "timeoutMs must be a finite non-negative number");
  }
  return value;
}

export function setDefaultTimeout(timeoutMs: number): void {
  if (typeof timeoutMs !== "number" || !Number.isFinite(timeoutMs) || timeoutMs < 0) {
    throw new RangeError("timeoutMs must be a finite non-negative number");
  }
  defaultTimeoutMs = timeoutMs;
}

export function getDefaultTimeout(): number {
  return defaultTimeoutMs;
}

function assertValidOptions(options: unknown): asserts options is InvokeOptions {
  if (typeof options !== "object" || options === null || Array.isArray(options)) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidRequest, "invoke options must be an object");
  }
  const signal = (options as InvokeOptions).signal;
  if (
    signal !== undefined &&
    (typeof signal !== "object" ||
      signal === null ||
      typeof signal.aborted !== "boolean" ||
      typeof signal.addEventListener !== "function" ||
      typeof signal.removeEventListener !== "function")
  ) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidRequest, "signal must be an AbortSignal");
  }
}

function resolveTransport(runtime: BloodyRuntimeWindow | undefined): Transport | undefined {
  if (runtime === undefined) {
    return undefined;
  }
  const post = runtime.__BLOODY_POST__;
  if (typeof post === "function") {
    return (envelope) => post.call(runtime, envelope);
  }
  const handler = runtime.webkit?.messageHandlers?.bloody;
  const postMessage = handler?.postMessage;
  if (typeof postMessage === "function") {
    return (envelope) => postMessage.call(handler, envelope);
  }
  return undefined;
}

function tryParseJson(value: string): { readonly parsed: true; readonly value: unknown } | { readonly parsed: false } {
  const trimmed = value.trim();
  if (trimmed.length === 0) {
    return { parsed: false };
  }
  try {
    return { parsed: true, value: JSON.parse(trimmed) as unknown };
  } catch {
    return { parsed: false };
  }
}

function decodeResponseBody(body: unknown): unknown {
  if (typeof body !== "string") {
    return body;
  }
  const parsed = tryParseJson(body);
  return parsed.parsed ? parsed.value : body;
}

function toBloodyRpcError(raw: Record<string, unknown>): BloodyRpcError {
  const errorValue = raw.error;
  if (isRecord(errorValue)) {
    const rawCode = errorValue.code;
    const code =
      typeof rawCode === "number" && Number.isFinite(rawCode)
        ? rawCode
        : typeof raw.code === "number" && Number.isFinite(raw.code)
          ? raw.code
          : BloodyRpcErrorCode.InternalError;
    const rawMessage = errorValue.message;
    const message =
      typeof rawMessage === "string" && rawMessage.length > 0 ? rawMessage : "IPC request failed";
    return new BloodyRpcError(code, message, errorValue.data);
  }
  if (typeof errorValue === "string" && errorValue.length > 0) {
    const code = typeof raw.code === "number" && Number.isFinite(raw.code) ? raw.code : BloodyRpcErrorCode.InternalError;
    return new BloodyRpcError(code, errorValue, raw.data);
  }
  const code = typeof raw.code === "number" && Number.isFinite(raw.code) ? raw.code : BloodyRpcErrorCode.InternalError;
  const rawMessage = raw.message;
  const message = typeof rawMessage === "string" && rawMessage.length > 0 ? rawMessage : "IPC request failed";
  return new BloodyRpcError(code, message, raw.data);
}

function parseMaybeJson(raw: unknown): unknown {
  if (typeof raw !== "string") {
    return raw;
  }
  const parsed = tryParseJson(raw);
  return parsed.parsed ? parsed.value : raw;
}

function interpretResponse(raw: unknown, requestId: number, allowUndefinedResult: boolean): InterpretedResponse {
  if (raw === undefined) {
    return allowUndefinedResult ? { kind: "ok", value: undefined } : { kind: "pending" };
  }
  const value = parseMaybeJson(raw);
  if (!isRecord(value)) {
    return { kind: "ok", value };
  }
  const hasEnvelopeShape = "result" in value || "error" in value || "ok" in value || "body" in value;
  if (!hasEnvelopeShape) {
    return { kind: "ok", value };
  }
  const rawId = value.id;
  if (typeof rawId === "number" && Number.isInteger(rawId) && rawId !== requestId) {
    return { kind: "pending" };
  }
  const errorValue = value.error;
  if (errorValue !== undefined && errorValue !== null) {
    return { kind: "error", error: toBloodyRpcError(value) };
  }
  if (value.ok === false) {
    return { kind: "error", error: toBloodyRpcError(value) };
  }
  if ("result" in value) {
    return { kind: "ok", value: value.result };
  }
  if ("body" in value) {
    return { kind: "ok", value: decodeResponseBody(value.body) };
  }
  if (value.ok === true) {
    return { kind: "ok", value: undefined };
  }
  return { kind: "ok", value };
}

function toTransportError(error: unknown, action: string): BloodyRpcError {
  if (isBloodyRpcError(error)) {
    return error;
  }
  const detail = error instanceof Error && error.message.length > 0 ? error.message : "unknown transport failure";
  return new BloodyRpcError(
    BloodyRpcErrorCode.TransportUnavailable,
    `bloody-web IPC transport failed during ${action}: ${detail}`,
  );
}

function handleEmittedResponse(payload: unknown): void {
  const value = parseMaybeJson(payload);
  if (!isRecord(value)) {
    return;
  }
  const candidate = typeof value.id !== "number" && isRecord(value.response) ? value.response : value;
  const idValue = candidate.id;
  if (typeof idValue !== "number" || !Number.isInteger(idValue)) {
    return;
  }
  const pending = pendingRequests.get(idValue);
  if (pending !== undefined) {
    pending.handleResponse(candidate, true);
  }
}

function installResponseBridge(): void {
  if (responseBridgeInstalled) {
    return;
  }
  responseBridgeInstalled = true;
  for (const eventName of RESPONSE_EVENT_NAMES) {
    listen<unknown>(eventName, (payload) => {
      handleEmittedResponse(payload);
    });
  }
}

export function invoke<T = unknown>(
  cmd: string,
  args: Record<string, unknown> = {},
  options: InvokeOptions = {},
): Promise<T> {
  return new Promise<T>((resolve, reject) => {
    try {
      validateCommandName(cmd);
      if (!isRecord(args)) {
        throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "IPC arguments must be a plain object");
      }
      assertValidOptions(options);
    } catch (error) {
      reject(error instanceof Error ? error : new BloodyRpcError(BloodyRpcErrorCode.InvalidRequest, String(error)));
      return;
    }
    const runtime = getRuntimeWindow();
    const transport = resolveTransport(runtime);
    if (transport === undefined) {
      reject(
        new BloodyRpcError(
          BloodyRpcErrorCode.TransportUnavailable,
          "bloody-web native IPC transport is not available",
        ),
      );
      return;
    }
    let timeoutMs: number;
    try {
      timeoutMs = resolveRequestTimeoutMs(options);
    } catch (error) {
      reject(error instanceof Error ? error : new BloodyRpcError(BloodyRpcErrorCode.InvalidRequest, String(error)));
      return;
    }
    installResponseBridge();
    ensureEventBridge();
    const id = nextRequestId();
    const params: Record<string, unknown> = { ...args };
    const envelope: BloodyRequestEnvelope = { id, cmd, params };
    const signal = options.signal;
    let settled = false;
    let timer: ReturnType<typeof setTimeout> | undefined;
    let abortListener: (() => void) | undefined;

    const cleanup = (): void => {
      if (timer !== undefined) {
        clearTimeout(timer);
        timer = undefined;
      }
      if (signal !== undefined && abortListener !== undefined) {
        signal.removeEventListener("abort", abortListener);
        abortListener = undefined;
      }
      pendingRequests.delete(id);
    };

    const fail = (error: BloodyRpcError): void => {
      if (settled) {
        return;
      }
      settled = true;
      cleanup();
      reject(error);
    };

    const handleResponse = (raw: unknown, allowUndefinedResult: boolean): void => {
      if (settled) {
        return;
      }
      const outcome = interpretResponse(raw, id, allowUndefinedResult);
      if (outcome.kind === "pending") {
        return;
      }
      if (outcome.kind === "error") {
        fail(outcome.error);
        return;
      }
      settled = true;
      cleanup();
      resolve(outcome.value as T);
    };

    if (timeoutMs > 0) {
      timer = setTimeout(() => {
        fail(
          new BloodyRpcError(
            BloodyRpcErrorCode.RequestTimeout,
            `bloody-web IPC request timed out after ${timeoutMs}ms: ${cmd}`,
          ),
        );
      }, timeoutMs);
    }

    if (signal !== undefined) {
      if (signal.aborted) {
        fail(new BloodyRpcError(BloodyRpcErrorCode.RequestAborted, `bloody-web IPC request aborted: ${cmd}`));
        return;
      }
      abortListener = () => {
        fail(new BloodyRpcError(BloodyRpcErrorCode.RequestAborted, `bloody-web IPC request aborted: ${cmd}`));
      };
      signal.addEventListener("abort", abortListener, { once: true });
    }

    pendingRequests.set(id, {
      handleResponse: (raw, allowUndefinedResult) => {
        handleResponse(raw, allowUndefinedResult);
      },
    });

    let transportResult: unknown;
    try {
      transportResult = transport(envelope);
    } catch (error) {
      fail(toTransportError(error, cmd));
      return;
    }

    if (isPromiseLike(transportResult)) {
      Promise.resolve(transportResult).then(
        (value) => {
          handleResponse(value, true);
        },
        (error: unknown) => {
          fail(toTransportError(error, cmd));
        },
      );
    } else if (transportResult !== undefined) {
      handleResponse(transportResult, false);
    }
  });
}
