/**
 * Native window controls and capability detection for bloody-web.
 * Uses direct window bridge hooks when provided, then JSON-RPC window commands, then browser fallbacks.
 */

import { listen } from "./events.ts";
import {
  BloodyRpcError,
  BloodyRpcErrorCode,
  getRuntimeWindow,
  invoke,
  type BloodyNativeWindowBridge,
  type BloodyRuntimeWindow,
} from "./ipc.ts";

export type UnlistenFn = () => void;

export type Theme = "light" | "dark";

export type SizeKind = "Logical" | "Physical";

export interface WindowSize {
  readonly width: number;
  readonly height: number;
  readonly type?: SizeKind | undefined;
}

export interface WindowPosition {
  readonly x: number;
  readonly y: number;
  readonly type?: SizeKind | undefined;
}

export interface Rect {
  readonly position: WindowPosition;
  readonly size: WindowSize;
}

export interface Monitor {
  readonly name?: string | null | undefined;
  readonly size: WindowSize;
  readonly position: WindowPosition;
  readonly scaleFactor: number;
  readonly workArea?: Rect | undefined;
}

export interface CloseRequestedEvent {
  preventDefault(): void;
  isPreventDefault(): boolean;
}

export interface FileDropEvent {
  readonly paths: readonly string[];
  readonly position: { readonly x: number; readonly y: number } | null;
}

export interface WebviewWindowOptions {
  readonly title?: string | undefined;
  readonly width?: number | undefined;
  readonly height?: number | undefined;
  readonly x?: number | undefined;
  readonly y?: number | undefined;
  readonly resizable?: boolean | undefined;
  readonly fullscreen?: boolean | undefined;
  readonly decorations?: boolean | undefined;
  readonly transparent?: boolean | undefined;
  readonly alwaysOnTop?: boolean | undefined;
}

const WINDOW_CLOSE_REQUESTED_EVENT = "window.close-requested";
const WINDOW_FILE_DROP_EVENT = "window.file-drop";

function isRecord(value: unknown): value is Record<string, unknown> {
  return typeof value === "object" && value !== null && !Array.isArray(value);
}

function assertLabel(label: unknown): asserts label is string {
  if (
    typeof label !== "string" ||
    label.trim().length === 0 ||
    /[\u0000-\u001f\u007f]/.test(label)
  ) {
    throw new BloodyRpcError(
      BloodyRpcErrorCode.InvalidParams,
      "window label must be a non-empty string without control characters",
    );
  }
}

function assertBoolean(value: unknown, name: string): asserts value is boolean {
  if (typeof value !== "boolean") {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, `${name} must be a boolean`);
  }
}

function assertFiniteNumber(value: unknown, name: string): asserts value is number {
  if (typeof value !== "number" || !Number.isFinite(value)) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, `${name} must be a finite number`);
  }
}

function assertSizeKind(value: unknown, name: string): asserts value is SizeKind | undefined {
  if (value !== undefined && value !== "Logical" && value !== "Physical") {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, `${name}.type must be Logical or Physical`);
  }
}

function normalizeSize(size: unknown, name: string): WindowSize {
  if (!isRecord(size)) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, `${name} must be an object`);
  }
  assertFiniteNumber(size.width, `${name}.width`);
  assertFiniteNumber(size.height, `${name}.height`);
  if (size.width < 0 || size.height < 0) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, `${name} must be non-negative`);
  }
  assertSizeKind(size.type, name);
  return size.type === undefined
    ? { width: size.width, height: size.height }
    : { width: size.width, height: size.height, type: size.type };
}

function normalizePosition(position: unknown, name: string): WindowPosition {
  if (!isRecord(position)) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, `${name} must be an object`);
  }
  assertFiniteNumber(position.x, `${name}.x`);
  assertFiniteNumber(position.y, `${name}.y`);
  assertSizeKind(position.type, name);
  return position.type === undefined
    ? { x: position.x, y: position.y }
    : { x: position.x, y: position.y, type: position.type };
}

function normalizeRect(rect: unknown, name: string): Rect {
  if (!isRecord(rect)) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, `${name} must be an object`);
  }
  return {
    position: normalizePosition(rect.position, `${name}.position`),
    size: normalizeSize(rect.size, `${name}.size`),
  };
}

function normalizeMonitor(monitor: unknown): Monitor {
  if (!isRecord(monitor)) {
    throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, "monitor entry must be an object");
  }
  assertFiniteNumber(monitor.scaleFactor, "monitor.scaleFactor");
  const size = normalizeSize(monitor.size, "monitor.size");
  const position = normalizePosition(monitor.position, "monitor.position");
  const nameValue = monitor.name;
  if (nameValue !== undefined && nameValue !== null && typeof nameValue !== "string") {
    throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, "monitor.name must be a string or null");
  }
  const workArea = monitor.workArea === undefined ? undefined : normalizeRect(monitor.workArea, "monitor.workArea");
  return nameValue === undefined && workArea === undefined
    ? { size, position, scaleFactor: monitor.scaleFactor }
    : {
        ...(nameValue === undefined ? {} : { name: nameValue }),
        size,
        position,
        scaleFactor: monitor.scaleFactor,
        ...(workArea === undefined ? {} : { workArea }),
      };
}

function assertTheme(theme: unknown): asserts theme is Theme | null {
  if (theme !== null && theme !== "light" && theme !== "dark") {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "theme must be light, dark, or null");
  }
}

function currentLabel(): string {
  const runtime = getRuntimeWindow();
  const label = runtime?.__BLOODY_WINDOW_LABEL__;
  return typeof label === "string" && label.length > 0 ? label : "main";
}

function payloadLabel(payload: unknown): string | undefined {
  if (!isRecord(payload)) {
    return undefined;
  }
  const label = payload.label;
  return typeof label === "string" && label.length > 0 ? label : undefined;
}

export class WebviewWindow {
  readonly label: string;

  constructor(label: string, options?: WebviewWindowOptions) {
    assertLabel(label);
    if (options !== undefined && !isRecord(options)) {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "window options must be an object");
    }
    this.label = label;
  }

  private command<T = void>(cmd: string, args: Record<string, unknown> = {}): Promise<T> {
    return invoke<T>(cmd, { label: this.label, ...args });
  }

  async show(): Promise<void> {
    return this.command("window.show");
  }

  async hide(): Promise<void> {
    return this.command("window.hide");
  }

  async focus(): Promise<void> {
    return this.command("window.focus");
  }

  async minimize(): Promise<void> {
    return this.command("window.minimize");
  }

  async unminimize(): Promise<void> {
    return this.command("window.unminimize");
  }

  async maximize(): Promise<void> {
    return this.command("window.maximize");
  }

  async unmaximize(): Promise<void> {
    return this.command("window.unmaximize");
  }

  async setFullscreen(fullscreen: boolean): Promise<void> {
    assertBoolean(fullscreen, "fullscreen");
    return this.command("window.setFullscreen", { fullscreen });
  }

  async center(): Promise<void> {
    return this.command("window.center");
  }

  async setTitle(title: string): Promise<void> {
    assertTitle(title);
    return this.command("window.setTitle", { title });
  }

  async setSize(size: WindowSize): Promise<void> {
    return this.command("window.setSize", { size: normalizeSize(size, "size") });
  }

  async setPosition(position: WindowPosition): Promise<void> {
    return this.command("window.setPosition", { position: normalizePosition(position, "position") });
  }

  async setMinSize(size: WindowSize): Promise<void> {
    return this.command("window.setMinSize", { size: normalizeSize(size, "size") });
  }

  async setMaxSize(size: WindowSize): Promise<void> {
    return this.command("window.setMaxSize", { size: normalizeSize(size, "size") });
  }

  async setResizable(resizable: boolean): Promise<void> {
    assertBoolean(resizable, "resizable");
    return this.command("window.setResizable", { resizable });
  }

  async setDecorations(decorations: boolean): Promise<void> {
    assertBoolean(decorations, "decorations");
    return this.command("window.setDecorations", { decorations });
  }

  async setAlwaysOnTop(alwaysOnTop: boolean): Promise<void> {
    assertBoolean(alwaysOnTop, "alwaysOnTop");
    return this.command("window.setAlwaysOnTop", { alwaysOnTop });
  }

  async setSkipTaskbar(skip: boolean): Promise<void> {
    assertBoolean(skip, "skip");
    return this.command("window.setSkipTaskbar", { skipTaskbar: skip });
  }

  async setShadow(enable: boolean): Promise<void> {
    assertBoolean(enable, "enable");
    return this.command("window.setShadow", { enable });
  }

  async setTheme(theme: Theme | null): Promise<void> {
    assertTheme(theme);
    return this.command("window.setTheme", { theme });
  }

  async startDragging(): Promise<void> {
    return this.command("window.startDragging");
  }

  async openDevtools(): Promise<void> {
    return this.command("window.openDevtools");
  }

  async innerSize(): Promise<WindowSize> {
    const raw = await this.command<unknown>("window.innerSize");
    return normalizeSize(raw, "innerSize");
  }

  async scaleFactor(): Promise<number> {
    const raw = await this.command<unknown>("window.scaleFactor");
    if (typeof raw !== "number" || !Number.isFinite(raw) || raw <= 0) {
      throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, "window.scaleFactor must be a positive number");
    }
    return raw;
  }

  async theme(): Promise<Theme> {
    const raw = await this.command<unknown>("window.theme");
    if (raw !== "light" && raw !== "dark") {
      throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, "window.theme must be light or dark");
    }
    return raw;
  }

  async availableMonitors(): Promise<Monitor[]> {
    const raw = await this.command<unknown>("window.availableMonitors");
    if (!Array.isArray(raw)) {
      throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, "window.availableMonitors must return an array");
    }
    return raw.map((entry) => normalizeMonitor(entry));
  }

  async onCloseRequested(handler: (event: CloseRequestedEvent) => void): Promise<UnlistenFn> {
    if (typeof handler !== "function") {
      throw new TypeError("onCloseRequested handler must be a function");
    }
    const label = this.label;
    const unsubscribe = listen<unknown>(WINDOW_CLOSE_REQUESTED_EVENT, (payload) => {
      const eventLabel = payloadLabel(payload);
      if (eventLabel !== undefined && eventLabel !== label) {
        return;
      }
      let prevented = false;
      const event: CloseRequestedEvent = {
        preventDefault: () => {
          prevented = true;
        },
        isPreventDefault: () => prevented,
      };
      handler(event);
    });
    return Promise.resolve(unsubscribe);
  }

  async onFileDrop(handler: (event: FileDropEvent) => void): Promise<UnlistenFn> {
    if (typeof handler !== "function") {
      throw new TypeError("onFileDrop handler must be a function");
    }
    const label = this.label;
    const unsubscribe = listen<unknown>(WINDOW_FILE_DROP_EVENT, (payload) => {
      const eventLabel = payloadLabel(payload);
      if (eventLabel !== undefined && eventLabel !== label) {
        return;
      }
      const record = isRecord(payload) ? payload : undefined;
      const rawPaths = Array.isArray(payload) ? payload : record?.paths;
      if (!Array.isArray(rawPaths) || !rawPaths.every((entry) => typeof entry === "string")) {
        return;
      }
      const paths = rawPaths as string[];
      let position: { readonly x: number; readonly y: number } | null = null;
      if (record !== undefined && isRecord(record.position)) {
        const x = record.position.x;
        const y = record.position.y;
        if (typeof x === "number" && Number.isFinite(x) && typeof y === "number" && Number.isFinite(y)) {
          position = { x, y };
        }
      }
      handler({ paths, position });
    });
    return Promise.resolve(unsubscribe);
  }

  async close(): Promise<void> {
    return this.command("window.close");
  }
}
export function getCurrentWindow(): WebviewWindow {
  return new WebviewWindow(currentLabel());
}

export function getByLabel(label: string): WebviewWindow {
  return new WebviewWindow(label);
}

export async function getAllWindows(): Promise<WebviewWindow[]> {
  const raw = await invoke<unknown>("window.getAll");
  if (!Array.isArray(raw)) {
    throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, "window.getAll must return an array of labels");
  }
  return raw.map((entry) => {
    if (typeof entry !== "string") {
      throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, "window.getAll entries must be strings");
    }
    return new WebviewWindow(entry);
  });
}

export async function createWindow(label: string, options?: WebviewWindowOptions): Promise<WebviewWindow> {
  assertLabel(label);
  const payload: Record<string, unknown> = { label };
  if (options !== undefined) {
    if (!isRecord(options)) {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "window options must be an object");
    }
    for (const [key, value] of Object.entries(options)) {
      if (value !== undefined) {
        payload[key] = value;
      }
    }
  }
  return invoke<unknown>("window.create", payload).then(() => new WebviewWindow(label));
}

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
