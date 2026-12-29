/**
 * Native-to-frontend event bridge for `window.__BLOODY_EMIT__`.
 * Installs a single safe dispatcher per window and isolates listener failures.
 */

import { getRuntimeWindow, hasInvokeTransport, invoke } from "./ipc.ts";

type EventListener = (payload: unknown) => void;

interface EmitterHost {
  __BLOODY_EMIT__?: unknown;
  __BLOODY_POST__?: unknown;
}

interface ParsedEvent {
  readonly event: string;
  readonly payload: unknown;
}

const listeners = new Map<string, Set<EventListener>>();
const installedHosts = new WeakSet<object>();

function isRecord(value: unknown): value is Record<string, unknown> {
  return typeof value === "object" && value !== null && !Array.isArray(value);
}

function getEmitterHost(): EmitterHost | undefined {
  const globalObject = globalThis as unknown as { window?: unknown } & Partial<EmitterHost>;
  const candidate = globalObject.window;
  if (candidate !== undefined && candidate !== null && (typeof candidate === "object" || typeof candidate === "function")) {
    return candidate as EmitterHost;
  }
  if (typeof globalObject.__BLOODY_EMIT__ === "function" || typeof globalObject.__BLOODY_POST__ === "function") {
    return globalObject as EmitterHost;
  }
  return undefined;
}

function fromObject(value: unknown): ParsedEvent | undefined {
  if (!isRecord(value)) {
    return undefined;
  }
  const candidate = value.event ?? value.topic ?? value.type ?? value.name;
  if (typeof candidate !== "string" || candidate.length === 0) {
    return undefined;
  }
  let payload: unknown;
  if ("payload" in value) {
    payload = value.payload;
  } else if ("data" in value) {
    payload = value.data;
  } else {
    payload = value;
  }
  return { event: candidate, payload };
}

function parseEmittedArgs(args: readonly unknown[]): ParsedEvent | undefined {
  const first = args[0];
  if (first === undefined) {
    return undefined;
  }
  if (args.length >= 2 && typeof first === "string") {
    return { event: first, payload: args[1] };
  }
  if (typeof first === "string") {
    const trimmed = first.trim();
    if (trimmed.startsWith("{")) {
      try {
        const parsed: unknown = JSON.parse(trimmed);
        const fromJson = fromObject(parsed);
        if (fromJson !== undefined) {
          return fromJson;
        }
      } catch {
        return { event: first, payload: undefined };
      }
    }
    return { event: first, payload: undefined };
  }
  if (Array.isArray(first)) {
    const eventName = first[0];
    if (typeof eventName === "string" && eventName.length > 0) {
      return { event: eventName, payload: first[1] };
    }
    return undefined;
  }
  return fromObject(first);
}

function dispatchToListeners(event: string, payload: unknown): void {
  const subscribers = listeners.get(event);
  if (subscribers === undefined || subscribers.size === 0) {
    return;
  }
  for (const listener of [...subscribers]) {
    try {
      listener(payload);
    } catch {
      void 0;
    }
  }
}

function dispatchEmitted(args: readonly unknown[]): void {
  const parsed = parseEmittedArgs(args);
  if (parsed === undefined) {
    return;
  }
  dispatchToListeners(parsed.event, parsed.payload);
}

function assertEventName(event: unknown): asserts event is string {
  if (typeof event !== "string" || event.trim().length === 0 || /[\u0000-\u001f\u007f]/.test(event)) {
    throw new TypeError("bloody-web event name must be a non-empty string without control characters");
  }
}

function assertWindowLabel(label: unknown): asserts label is string {
  if (typeof label !== "string" || label.trim().length === 0 || /[\u0000-\u001f\u007f]/.test(label)) {
    throw new TypeError("bloody-web window label must be a non-empty string without control characters");
  }
}

function currentWindowLabel(): string {
  const runtime = getRuntimeWindow();
  const label = runtime?.__BLOODY_WINDOW_LABEL__;
  return typeof label === "string" && label.length > 0 ? label : "main";
}

export function clearEventListeners(): void {
  listeners.clear();
}

/**
 * Ensures the active window exposes `window.__BLOODY_EMIT__` routed to SDK listeners.
 * Preserves and chains any previously installed emitter function safely.
 */
export function ensureEventBridge(): boolean {
  const host = getEmitterHost();
  if (host === undefined) {
    return false;
  }
  if (installedHosts.has(host)) {
    return true;
  }
  let previous: unknown;
  try {
    previous = host.__BLOODY_EMIT__;
  } catch {
    previous = undefined;
  }
  const bridge = (...args: unknown[]): void => {
    try {
      dispatchEmitted(args);
    } catch {
      void 0;
    }
    if (typeof previous === "function" && previous !== bridge) {
      try {
        (previous as (...bridgeArgs: unknown[]) => unknown).apply(host, args);
      } catch {
        void 0;
      }
    }
  };
  try {
    host.__BLOODY_EMIT__ = bridge;
  } catch {
    return false;
  }
  installedHosts.add(host);
  return true;
}

/**
 * Subscribes to a native event emitted through `window.__BLOODY_EMIT__`.
 * Returns an idempotent unsubscribe function.
 */
export function listen<T = unknown>(event: string, callback: (payload: T) => void): () => void {
  if (typeof event !== "string" || event.length === 0) {
    throw new TypeError("bloody-web listen: event must be a non-empty string");
  }
  if (typeof callback !== "function") {
    throw new TypeError("bloody-web listen: callback must be a function");
  }
  let subscribers = listeners.get(event);
  if (subscribers === undefined) {
    subscribers = new Set<EventListener>();
    listeners.set(event, subscribers);
  }
  const entry = callback as EventListener;
  subscribers.add(entry);
  ensureEventBridge();
  let active = true;
  return () => {
    if (!active) {
      return;
    }
    active = false;
    const current = listeners.get(event);
    if (current === undefined) {
      return;
    }
    current.delete(entry);
    if (current.size === 0) {
      listeners.delete(event);
    }
  };
}

export function once<T = unknown>(event: string, callback: (payload: T) => void): () => void {
  if (typeof callback !== "function") {
    throw new TypeError("bloody-web once: callback must be a function");
  }
  let active = true;
  let unsubscribe: (() => void) | undefined;
  const wrapped = (payload: unknown): void => {
    if (!active) {
      return;
    }
    active = false;
    const current = unsubscribe;
    unsubscribe = undefined;
    if (current !== undefined) {
      current();
    }
    callback(payload as T);
  };
  unsubscribe = listen<T>(event, wrapped);
  const cancel = (): void => {
    active = false;
    const current = unsubscribe;
    unsubscribe = undefined;
    if (current !== undefined) {
      current();
    }
  };
  return cancel;
}

export async function emit<T = unknown>(event: string, payload?: T): Promise<void> {
  assertEventName(event);
  if (hasInvokeTransport()) {
    await invoke<unknown>("event.emit", { event, payload });
    return;
  }
  dispatchToListeners(event, payload);
}

export async function emitTo<T = unknown>(windowLabel: string, event: string, payload?: T): Promise<void> {
  assertWindowLabel(windowLabel);
  assertEventName(event);
  if (hasInvokeTransport()) {
    await invoke<unknown>("event.emitTo", { target: windowLabel, event, payload });
    return;
  }
  if (windowLabel === currentWindowLabel()) {
    dispatchToListeners(event, payload);
  }
}
