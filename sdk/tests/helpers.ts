import assert from "node:assert/strict";
import { BloodyRpcError } from "../src/index.ts";

export function installWindow(windowObject: Record<string, unknown>): void {
  Object.defineProperty(globalThis, "window", {
    value: windowObject,
    configurable: true,
    writable: true,
  });
}

export function removeWindow(): void {
  Reflect.deleteProperty(globalThis, "window");
}

export function installFetch(
  fetchImpl: (input: string, init?: RequestInit) => Promise<Response>,
): () => void {
  const original = Object.getOwnPropertyDescriptor(globalThis, "fetch");
  Object.defineProperty(globalThis, "fetch", {
    value: fetchImpl,
    configurable: true,
    writable: true,
  });
  return () => {
    if (original !== undefined) {
      Object.defineProperty(globalThis, "fetch", original);
    } else {
      Reflect.deleteProperty(globalThis, "fetch");
    }
  };
}

export async function expectRpcError(
  promise: Promise<unknown>,
  expectedCode: number,
): Promise<BloodyRpcError> {
  try {
    await promise;
  } catch (error) {
    assert.ok(error instanceof BloodyRpcError, "expected a BloodyRpcError rejection");
    assert.equal(error.code, expectedCode);
    return error;
  }
  throw new Error("expected promise to reject with BloodyRpcError");
}

export function expectSyncRpcError(
  action: () => unknown,
  expectedCode: number,
): BloodyRpcError {
  try {
    action();
  } catch (error) {
    assert.ok(error instanceof BloodyRpcError, "expected a BloodyRpcError throw");
    assert.equal(error.code, expectedCode);
    return error;
  }
  throw new Error("expected action to throw BloodyRpcError");
}
