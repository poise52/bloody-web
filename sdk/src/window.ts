/**
 * Native window controls and capability detection for bloody-web.
 * Uses direct window bridge hooks when provided, then JSON-RPC window commands, then browser fallbacks.
 */

import {
  BloodyRpcError,
  BloodyRpcErrorCode,
  getRuntimeWindow,
  invoke,
  type BloodyNativeWindowBridge,
  type BloodyRuntimeWindow,
} from "./ipc.ts";

function getNativeBridge(runtime: BloodyRuntimeWindow | undefined): BloodyNativeWindowBridge | undefined {
  if (runtime === undefined) {
    return undefined;
  }
  const candidate = runtime.__BLOODY_WINDOW__;
  if (typeof candidate !== "object" || candidate === null || Array.isArray(candidate)) {
    return undefined;
  }
  return candidate as BloodyNativeWindowBridge;
}

function hasNativeTransport(runtime: BloodyRuntimeWindow | undefined): boolean {
  if (runtime === undefined) {
    return false;
  }
  if (typeof runtime.__BLOODY_POST__ === "function") {
    return true;
  }
  const handler = runtime.webkit?.messageHandlers?.bloody;
  return typeof handler?.postMessage === "function";
}

export function isNativeAvailable(): boolean {
  return hasNativeTransport(getRuntimeWindow());
}

function assertTitle(title: unknown): asserts title is string {
  if (typeof title !== "string" || title.includes("\u0000")) {
    throw new BloodyRpcError(
      BloodyRpcErrorCode.InvalidParams,
      "window title must be a string without null characters",
    );
  }
}

export async function setTitle(title: string): Promise<void> {
  assertTitle(title);
  const runtime = getRuntimeWindow();
  const bridge = getNativeBridge(runtime);
  const direct = bridge?.setTitle ?? bridge?.set_title;
  if (typeof direct === "function") {
    await Promise.resolve(direct.call(bridge, title));
    return;
  }
  if (hasNativeTransport(runtime)) {
    await invoke<unknown>("window.setTitle", { title });
    return;
  }
  const documentObject = runtime?.document;
  if (documentObject !== undefined && typeof documentObject === "object") {
    try {
      documentObject.title = title;
      return;
    } catch {
      void 0;
    }
  }
  await invoke<unknown>("window.setTitle", { title });
}

export async function close(): Promise<void> {
  const runtime = getRuntimeWindow();
  const bridge = getNativeBridge(runtime);
  const direct = bridge?.close;
  if (typeof direct === "function") {
    await Promise.resolve(direct.call(bridge));
    return;
  }
  if (hasNativeTransport(runtime)) {
    await invoke<unknown>("window.close", {});
    return;
  }
  if (runtime !== undefined && typeof runtime.close === "function") {
    runtime.close();
    return;
  }
  await invoke<unknown>("window.close", {});
}

export async function focus(): Promise<void> {
  const runtime = getRuntimeWindow();
  const bridge = getNativeBridge(runtime);
  const direct = bridge?.focus;
  if (typeof direct === "function") {
    await Promise.resolve(direct.call(bridge));
    return;
  }
  if (hasNativeTransport(runtime)) {
    await invoke<unknown>("window.focus", {});
    return;
  }
  if (runtime !== undefined && typeof runtime.focus === "function") {
    runtime.focus();
    return;
  }
  await invoke<unknown>("window.focus", {});
}
