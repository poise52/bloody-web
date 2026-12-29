/**
 * Typed zero-dependency invoke wrappers for bloody-web native plugins.
 * Each namespace maps to a capability-gated plugin surface in the native host.
 */

import { BloodyRpcError, BloodyRpcErrorCode, invoke } from "./ipc.ts";

function compact(record: Record<string, unknown>): Record<string, unknown> {
  const out: Record<string, unknown> = {};
  for (const [key, value] of Object.entries(record)) {
    if (value !== undefined) {
      out[key] = value;
    }
  }
  return out;
}

function assertText(value: unknown, name: string): asserts value is string {
  if (typeof value !== "string" || value.trim().length === 0 || value.includes("\u0000")) {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, `${name} must be a non-empty string`);
  }
}

function toBytes(value: unknown, name: string): Uint8Array {
  if (value instanceof Uint8Array) {
    return value;
  }
  if (value instanceof ArrayBuffer) {
    return new Uint8Array(value);
  }
  if (Array.isArray(value)) {
    for (const entry of value) {
      if (typeof entry !== "number" || !Number.isInteger(entry) || entry < 0 || entry > 255) {
        throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, `${name} contains an invalid byte`);
      }
    }
    return new Uint8Array(value as number[]);
  }
  if (value === undefined || value === null) {
    return new Uint8Array(0);
  }
  throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, `${name} must be binary data`);
}

export interface FsOptions {
  readonly baseDir?: number | undefined;
  readonly dir?: number | undefined;
}

export interface DirEntry {
  readonly name: string;
  readonly isDirectory: boolean;
  readonly isFile: boolean;
  readonly isSymlink: boolean;
}

export interface FileInfo {
  readonly isFile: boolean;
  readonly isDirectory: boolean;
  readonly isSymlink: boolean;
  readonly size: number;
  readonly mtime: number | null;
  readonly birthtime: number | null;
}

export const fs = {
  async readTextFile(path: string, options?: FsOptions): Promise<string> {
    assertText(path, "path");
    return invoke<string>("fs.readTextFile", compact({ path, ...options }));
  },
  async readFile(path: string, options?: FsOptions): Promise<Uint8Array> {
    assertText(path, "path");
    const raw = await invoke<unknown>("fs.readFile", compact({ path, ...options }));
    return toBytes(raw, "fs.readFile result");
  },
  async writeTextFile(path: string, contents: string, options?: FsOptions): Promise<void> {
    assertText(path, "path");
    if (typeof contents !== "string") {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "contents must be a string");
    }
    return invoke<void>("fs.writeTextFile", compact({ path, contents, ...options }));
  },
  async writeFile(path: string, data: Uint8Array, options?: FsOptions): Promise<void> {
    assertText(path, "path");
    if (!(data instanceof Uint8Array)) {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "data must be a Uint8Array");
    }
    return invoke<void>("fs.writeFile", compact({ path, data: Array.from(data), ...options }));
  },
  async exists(path: string, options?: FsOptions): Promise<boolean> {
    assertText(path, "path");
    return invoke<boolean>("fs.exists", compact({ path, ...options }));
  },
  async mkdir(path: string, options?: FsOptions & { recursive?: boolean | undefined }): Promise<void> {
    assertText(path, "path");
    return invoke<void>("fs.mkdir", compact({ path, ...options }));
  },
  async remove(path: string, options?: FsOptions & { recursive?: boolean | undefined }): Promise<void> {
    assertText(path, "path");
    return invoke<void>("fs.remove", compact({ path, ...options }));
  },
  async rename(oldPath: string, newPath: string, options?: FsOptions): Promise<void> {
    assertText(oldPath, "oldPath");
    assertText(newPath, "newPath");
    return invoke<void>("fs.rename", compact({ oldPath, newPath, ...options }));
  },
  async readDir(path: string, options?: FsOptions): Promise<DirEntry[]> {
    assertText(path, "path");
    return invoke<DirEntry[]>("fs.readDir", compact({ path, ...options }));
  },
  async stat(path: string, options?: FsOptions): Promise<FileInfo> {
    assertText(path, "path");
    return invoke<FileInfo>("fs.stat", compact({ path, ...options }));
  },
  async copyFile(source: string, destination: string, options?: FsOptions): Promise<void> {
    assertText(source, "source");
    assertText(destination, "destination");
    return invoke<void>("fs.copyFile", compact({ source, destination, ...options }));
  },
};

export interface DialogFilter {
  readonly name: string;
  readonly extensions: readonly string[];
}

export interface OpenDialogOptions {
  readonly title?: string | undefined;
  readonly defaultPath?: string | undefined;
  readonly filters?: readonly DialogFilter[] | undefined;
  readonly multiple?: boolean | undefined;
  readonly directory?: boolean | undefined;
  readonly recursive?: boolean | undefined;
  readonly canCreateDirectories?: boolean | undefined;
}

export interface SaveDialogOptions {
  readonly title?: string | undefined;
  readonly defaultPath?: string | undefined;
  readonly filters?: readonly DialogFilter[] | undefined;
  readonly canCreateDirectories?: boolean | undefined;
}

export interface MessageDialogOptions {
  readonly title?: string | undefined;
  readonly kind?: "info" | "warning" | "error" | undefined;
  readonly okLabel?: string | undefined;
  readonly cancelLabel?: string | undefined;
}

export const dialog = {
  async open(options?: OpenDialogOptions): Promise<string | string[] | null> {
    return invoke<string | string[] | null>("dialog.open", compact({ ...options }));
  },
  async save(options?: SaveDialogOptions): Promise<string | null> {
    return invoke<string | null>("dialog.save", compact({ ...options }));
  },
  async message(message: string, options?: MessageDialogOptions): Promise<boolean> {
    if (typeof message !== "string") {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "message must be a string");
    }
    return invoke<boolean>("dialog.message", compact({ message, ...options }));
  },
  async ask(message: string, options?: MessageDialogOptions): Promise<boolean> {
    if (typeof message !== "string") {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "message must be a string");
    }
    return invoke<boolean>("dialog.ask", compact({ message, ...options }));
  },
  async confirm(message: string, options?: MessageDialogOptions): Promise<boolean> {
    if (typeof message !== "string") {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "message must be a string");
    }
    return invoke<boolean>("dialog.confirm", compact({ message, ...options }));
  },
};

export const clipboard = {
  async writeText(text: string): Promise<void> {
    if (typeof text !== "string") {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "text must be a string");
    }
    return invoke<void>("clipboard.writeText", { text });
  },
  async readText(): Promise<string> {
    return invoke<string>("clipboard.readText", {});
  },
};

export type NotificationPermission = "granted" | "denied" | "default";

export interface NotificationOptions {
  readonly title: string;
  readonly body?: string | undefined;
  readonly icon?: string | undefined;
}

export const notification = {
  async isPermissionGranted(): Promise<boolean> {
    return invoke<boolean>("notification.isPermissionGranted", {});
  },
  async requestPermission(): Promise<NotificationPermission> {
    return invoke<NotificationPermission>("notification.requestPermission", {});
  },
  async sendNotification(options: NotificationOptions): Promise<void> {
    if (typeof options !== "object" || options === null || typeof options.title !== "string") {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "notification options require a string title");
    }
    return invoke<void>("notification.send", compact({ ...options }));
  },
};

export interface TrayMenuItem {
  readonly id: string;
  readonly text: string;
  readonly enabled?: boolean | undefined;
  readonly accelerator?: string | undefined;
}

export const tray = {
  async setMenu(menu: readonly TrayMenuItem[]): Promise<void> {
    return invoke<void>("tray.setMenu", { menu });
  },
  async setTooltip(tooltip: string): Promise<void> {
    if (typeof tooltip !== "string") {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "tooltip must be a string");
    }
    return invoke<void>("tray.setTooltip", { tooltip });
  },
  async setIcon(icon: Uint8Array | string): Promise<void> {
    if (typeof icon === "string") {
      assertText(icon, "icon");
      return invoke<void>("tray.setIcon", { icon });
    }
    if (!(icon instanceof Uint8Array)) {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "icon must be a Uint8Array or string");
    }
    return invoke<void>("tray.setIcon", { icon: Array.from(icon) });
  },
  async setVisible(visible: boolean): Promise<void> {
    if (typeof visible !== "boolean") {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "visible must be a boolean");
    }
    return invoke<void>("tray.setVisible", { visible });
  },
  async destroy(): Promise<void> {
    return invoke<void>("tray.destroy", {});
  },
};

export const shortcuts = {
  async register(accelerator: string, handlerId: string): Promise<void> {
    assertText(accelerator, "accelerator");
    assertText(handlerId, "handlerId");
    return invoke<void>("shortcuts.register", { accelerator, handlerId });
  },
  async unregister(accelerator: string): Promise<void> {
    assertText(accelerator, "accelerator");
    return invoke<void>("shortcuts.unregister", { accelerator });
  },
  async unregisterAll(): Promise<void> {
    return invoke<void>("shortcuts.unregisterAll", {});
  },
  async isRegistered(accelerator: string): Promise<boolean> {
    assertText(accelerator, "accelerator");
    return invoke<boolean>("shortcuts.isRegistered", { accelerator });
  },
};

export interface ShellExecuteOptions {
  readonly cwd?: string | undefined;
  readonly env?: Record<string, string> | undefined;
  readonly clearEnv?: boolean | undefined;
  readonly encoding?: string | undefined;
  readonly timeoutMs?: number | undefined;
}

export interface ShellOutput {
  readonly code: number | null;
  readonly stdout: string;
  readonly stderr: string;
}

export const shell = {
  async open(target: string, openWith?: string): Promise<void> {
    assertText(target, "target");
    return invoke<void>("shell.open", compact({ target, openWith }));
  },
  async execute(program: string, args: readonly string[], options?: ShellExecuteOptions): Promise<ShellOutput> {
    assertText(program, "program");
    if (!Array.isArray(args) || !args.every((entry) => typeof entry === "string")) {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "args must be an array of strings");
    }
    return invoke<ShellOutput>("shell.execute", compact({ program, args, ...options }));
  },
};

export const opener = {
  async openUrl(url: string): Promise<void> {
    assertText(url, "url");
    return invoke<void>("opener.openUrl", { url });
  },
  async openPath(path: string): Promise<void> {
    assertText(path, "path");
    return invoke<void>("opener.openPath", { path });
  },
  async revealItemInDir(path: string): Promise<void> {
    assertText(path, "path");
    return invoke<void>("opener.revealItemInDir", { path });
  },
};

export const store = {
  async get<T = unknown>(key: string): Promise<T | null> {
    assertText(key, "key");
    return invoke<T | null>("store.get", { key });
  },
  async set(key: string, value: unknown): Promise<void> {
    assertText(key, "key");
    return invoke<void>("store.set", { key, value });
  },
  async delete(key: string): Promise<void> {
    assertText(key, "key");
    return invoke<void>("store.delete", { key });
  },
  async clear(): Promise<void> {
    return invoke<void>("store.clear", {});
  },
  async keys(): Promise<string[]> {
    return invoke<string[]>("store.keys", {});
  },
  async entries<T = unknown>(): Promise<Record<string, T>> {
    return invoke<Record<string, T>>("store.entries", {});
  },
};

export interface SqlOptions {
  readonly database?: string | undefined;
  readonly transaction?: boolean | undefined;
}

export interface SqlResult {
  readonly rowsAffected: number;
  readonly lastInsertId: number | null;
}

export const sql = {
  async execute(query: string, values: readonly unknown[] = [], options?: SqlOptions): Promise<SqlResult> {
    assertText(query, "query");
    return invoke<SqlResult>("sql.execute", compact({ query, values, ...options }));
  },
  async select<T = Record<string, unknown>>(
    query: string,
    values: readonly unknown[] = [],
    options?: SqlOptions,
  ): Promise<T[]> {
    assertText(query, "query");
    const rows = await invoke<unknown>("sql.select", compact({ query, values, ...options }));
    if (!Array.isArray(rows)) {
      throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, "sql.select must return an array of rows");
    }
    return rows as T[];
  },
};

export interface HttpRequest {
  readonly url: string;
  readonly method?: string | undefined;
  readonly headers?: Record<string, string> | undefined;
  readonly body?: string | Uint8Array | null | undefined;
  readonly timeoutMs?: number | undefined;
}

export interface HttpResponse {
  readonly status: number;
  readonly headers: Record<string, string>;
  readonly data: Uint8Array;
  readonly url: string;
}

export const http = {
  async fetch(request: HttpRequest): Promise<HttpResponse> {
    if (typeof request !== "object" || request === null || typeof request.url !== "string") {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "http request requires a string url");
    }
    assertText(request.url, "url");
    const body =
      request.body instanceof Uint8Array
        ? Array.from(request.body)
        : request.body;
    const raw = await invoke<unknown>(
      "http.fetch",
      compact({
        url: request.url,
        method: request.method,
        headers: request.headers,
        body,
        timeoutMs: request.timeoutMs,
      }),
    );
    if (typeof raw !== "object" || raw === null) {
      throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, "http.fetch response must be an object");
    }
    const record = raw as Record<string, unknown>;
    if (typeof record.status !== "number" || !Number.isInteger(record.status)) {
      throw new BloodyRpcError(BloodyRpcErrorCode.ProtocolError, "http.fetch response status must be an integer");
    }
    const headers: Record<string, string> = {};
    if (typeof record.headers === "object" && record.headers !== null && !Array.isArray(record.headers)) {
      for (const [key, value] of Object.entries(record.headers as Record<string, unknown>)) {
        if (typeof value === "string") {
          headers[key] = value;
        }
      }
    }
    return {
      status: record.status,
      headers,
      data: toBytes(record.data ?? record.body, "http.fetch response data"),
      url: typeof record.url === "string" ? record.url : request.url,
    };
  },
};

export const os = {
  async platform(): Promise<string> {
    return invoke<string>("os.platform", {});
  },
  async version(): Promise<string> {
    return invoke<string>("os.version", {});
  },
  async arch(): Promise<string> {
    return invoke<string>("os.arch", {});
  },
  async hostname(): Promise<string> {
    return invoke<string>("os.hostname", {});
  },
};

export interface WindowStateSnapshot {
  readonly width: number;
  readonly height: number;
  readonly x: number;
  readonly y: number;
  readonly maximized?: boolean | undefined;
  readonly minimized?: boolean | undefined;
  readonly fullscreen?: boolean | undefined;
  readonly visible?: boolean | undefined;
}

export const windowState = {
  async save(label?: string): Promise<void> {
    return invoke<void>("windowState.save", compact({ label }));
  },
  async restore(label?: string): Promise<void> {
    return invoke<void>("windowState.restore", compact({ label }));
  },
  async get(label?: string): Promise<WindowStateSnapshot | null> {
    return invoke<WindowStateSnapshot | null>("windowState.get", compact({ label }));
  },
};

export const process = {
  async exit(code = 0): Promise<void> {
    if (typeof code !== "number" || !Number.isInteger(code)) {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "exit code must be an integer");
    }
    return invoke<void>("process.exit", { code });
  },
  async relaunch(): Promise<void> {
    return invoke<void>("process.relaunch", {});
  },
};

export interface UpdaterOptions {
  readonly target?: string | undefined;
  readonly channel?: string | undefined;
}

export interface UpdateInfo {
  readonly version: string;
  readonly currentVersion: string;
  readonly date?: string | undefined;
  readonly body?: string | undefined;
}

export const updater = {
  async check(options?: UpdaterOptions): Promise<UpdateInfo | null> {
    return invoke<UpdateInfo | null>("updater.check", compact({ ...options }));
  },
  async install(): Promise<void> {
    return invoke<void>("updater.install", {});
  },
};

export type LogLevel = "trace" | "debug" | "info" | "warn" | "error";

function writeLog(level: LogLevel, message: string): Promise<void> {
  if (typeof message !== "string") {
    throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "log message must be a string");
  }
  return invoke<void>("log.write", { level, message });
}

export const log = {
  async trace(message: string): Promise<void> {
    return writeLog("trace", message);
  },
  async debug(message: string): Promise<void> {
    return writeLog("debug", message);
  },
  async info(message: string): Promise<void> {
    return writeLog("info", message);
  },
  async warn(message: string): Promise<void> {
    return writeLog("warn", message);
  },
  async error(message: string): Promise<void> {
    return writeLog("error", message);
  },
};

export const secrets = {
  async get(key: string): Promise<string | null> {
    assertText(key, "key");
    return invoke<string | null>("secrets.get", { key });
  },
  async set(key: string, value: string): Promise<void> {
    assertText(key, "key");
    if (typeof value !== "string") {
      throw new BloodyRpcError(BloodyRpcErrorCode.InvalidParams, "secret value must be a string");
    }
    return invoke<void>("secrets.set", { key, value });
  },
  async delete(key: string): Promise<void> {
    assertText(key, "key");
    return invoke<void>("secrets.delete", { key });
  },
  async has(key: string): Promise<boolean> {
    assertText(key, "key");
    return invoke<boolean>("secrets.has", { key });
  },
};
