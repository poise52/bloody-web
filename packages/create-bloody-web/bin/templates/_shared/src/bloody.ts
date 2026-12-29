import { invoke } from "@bloody-web/api";

export type PingSource = "native" | "preview";

export interface PingReply {
  readonly source: PingSource;
  readonly summary: string;
}

function hasNativeBridge(): boolean {
  if (typeof window === "undefined") {
    return false;
  }
  const candidate = (window as unknown as Record<string, unknown>).__BLOODY_POST__;
  return typeof candidate === "function";
}

function formatPayload(payload: unknown): string {
  if (typeof payload === "string") {
    return payload;
  }
  if (typeof payload === "number" || typeof payload === "boolean") {
    return String(payload);
  }
  if (payload === null || payload === undefined) {
    return "The backend returned an empty reply.";
  }
  try {
    const serialized = JSON.stringify(payload, null, 2);
    return serialized ?? String(payload);
  } catch {
    return "The backend returned an unserializable reply.";
  }
}

export async function pingBackend(message: string): Promise<PingReply> {
  if (!hasNativeBridge()) {
    return {
      source: "preview",
      summary: `Preview mode received "${message}". Native IPC is unavailable because window.__BLOODY_POST__ is not installed.`,
    };
  }

  const result = await invoke<unknown>("ping", { message });
  return {
    source: "native",
    summary: `ping replied: ${formatPayload(result)}`,
  };
}
