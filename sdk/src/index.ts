/**
 * Public entry point for `@bloody-web/api`, the strict TypeScript frontend SDK for bloody-web.
 */

export {
  BloodyRpcError,
  BloodyRpcErrorCode,
  DEFAULT_REQUEST_TIMEOUT_MS,
  getDefaultTimeout,
  invoke,
  isBloodyRpcError,
  setDefaultTimeout,
} from "./ipc.ts";
export type {
  BloodyNativeWindowBridge,
  BloodyRequestEnvelope,
  BloodyRuntimeWindow,
  InvokeOptions,
} from "./ipc.ts";

export {
  BINARY_FRAME_HEADER_SIZE,
  BINARY_FRAME_MAGIC,
  BINARY_FRAME_VERSION,
  decodeBinaryFrame,
  decodeBinaryFrameHeader,
  encodeBinaryFrame,
  encodeBinaryFrameHeader,
  invokeBinary,
} from "./binary.ts";
export type {
  BinaryFrame,
  BinaryFrameHeader,
  BinaryFrameHeaderFields,
  BinaryFrameInput,
} from "./binary.ts";

export { listen } from "./events.ts";
export { close, focus, isNativeAvailable, setTitle } from "./window.ts";
