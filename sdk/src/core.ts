/**
 * Core IPC entry module for `@bloody-web/api`.
 * Re-exports JSON-RPC invoke, streaming channels, cancellation, errors, and binary frames.
 */

export {
  BloodyRpcError,
  BloodyRpcErrorCode,
  Channel,
  DEFAULT_REQUEST_TIMEOUT_MS,
  cancelCommand,
  getDefaultTimeout,
  invoke,
  invokeWithId,
  isBloodyRpcError,
  setDefaultTimeout,
} from "./ipc.ts";
export type {
  BloodyNativeWindowBridge,
  BloodyRequestEnvelope,
  BloodyRuntimeWindow,
  ChannelMessageHandler,
  InvokeHandle,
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
