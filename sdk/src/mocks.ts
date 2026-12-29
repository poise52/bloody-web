/**
 * Test harness mocks for `@bloody-web/api`.
 * Provides Tauri-style mockIPC and clearMocks helpers without runtime dependencies.
 */

import { clearEventListeners } from "./events.ts";
import {
  clearActiveChannels,
  setMockInvokeCallback,
  type MockInvokeCallback,
} from "./ipc.ts";

export interface MockIpcOptions {
  readonly shouldMockEvents?: boolean | undefined;
}

export function mockIPC(callback: MockInvokeCallback, _options?: MockIpcOptions): void {
  if (typeof callback !== "function") {
    throw new TypeError("mockIPC callback must be a function");
  }
  setMockInvokeCallback(callback);
}

export function clearMocks(): void {
  setMockInvokeCallback(undefined);
  clearEventListeners();
  clearActiveChannels();
}
