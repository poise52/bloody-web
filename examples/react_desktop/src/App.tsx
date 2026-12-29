import { useCallback, useEffect, useState } from "react";
import { invoke, WebviewWindow } from "@bloody-web/api";

const mainWindow = new WebviewWindow("main");

type Source = "native" | "preview";

type CommandState =
  | { readonly phase: "idle" }
  | { readonly phase: "pending" }
  | { readonly phase: "success"; readonly source: Source; readonly summary: string }
  | { readonly phase: "error"; readonly message: string };

interface PingReply {
  readonly pong: boolean;
  readonly message: string;
}

interface AppInfoReply {
  readonly app: string;
  readonly version: string;
  readonly backend: string;
  readonly commands: readonly string[];
}

const PREVIEW_PING: PingReply = {
  pong: true,
  message: "pong (browser preview)",
};

const PREVIEW_INFO: AppInfoReply = {
  app: "example_react_desktop",
  version: "0.1.0",
  backend: "browser preview",
  commands: ["ping", "app_info"],
};

function hasNativeBridge(): boolean {
  if (typeof window === "undefined") {
    return false;
  }
  const runtime = window as unknown as Record<string, unknown>;
  if (typeof runtime.__BLOODY_POST__ === "function") {
    return true;
  }
  const webkit = runtime.webkit as
    | { readonly messageHandlers?: { readonly bloody?: { readonly postMessage?: unknown } } }
    | undefined;
  return typeof webkit?.messageHandlers?.bloody?.postMessage === "function";
}

async function runCommand<T>(
  cmd: string,
  preview: T,
): Promise<{ readonly source: Source; readonly value: T }> {
  if (!hasNativeBridge()) {
    return { source: "preview", value: preview };
  }
  const value = await invoke<T>(cmd, {});
  return { source: "native", value };
}

function formatSummary(value: unknown): string {
  if (typeof value === "string") {
    return value;
  }
  return JSON.stringify(value, null, 2) ?? String(value);
}

function statusText(state: CommandState): string {
  switch (state.phase) {
    case "idle":
      return "Ready.";
    case "pending":
      return "Calling the Blood backend...";
    case "success":
      return state.source === "native"
        ? "Reply received from the Blood backend."
        : "Preview reply generated in the browser.";
    case "error":
      return "Command failed.";
  }
}

function replyText(state: CommandState): string {
  switch (state.phase) {
    case "idle":
      return "No reply yet.";
    case "pending":
      return "Waiting for the response...";
    case "success":
      return state.summary;
    case "error":
      return state.message;
  }
}

function replySource(state: CommandState): string {
  switch (state.phase) {
    case "idle":
      return "idle";
    case "pending":
      return "pending";
    case "success":
      return state.source;
    case "error":
      return "error";
  }
}

export default function App() {
  const [state, setState] = useState<CommandState>({ phase: "idle" });
  const [activeCommand, setActiveCommand] = useState<string>("");
  const pending = state.phase === "pending";

  const run = useCallback(async (cmd: string): Promise<void> => {
    setActiveCommand(cmd);
    setState({ phase: "pending" });
    try {
      if (cmd === "ping") {
        const result = await runCommand<PingReply>("ping", PREVIEW_PING);
        setState({
          phase: "success",
          source: result.source,
          summary: formatSummary(result.value),
        });
      } else {
        const result = await runCommand<AppInfoReply>("app_info", PREVIEW_INFO);
        setState({
          phase: "success",
          source: result.source,
          summary: formatSummary(result.value),
        });
      }
    } catch (error) {
      const message = error instanceof Error ? error.message : "Unknown IPC error.";
      setState({ phase: "error", message });
    }
  }, []);

  useEffect(() => {
    void run("app_info");
  }, [run]);

  return (
    <>
      <a className="skip-link" href="#main">
        Skip to content
      </a>
      <header className="app-header">
        <h1>bloody-web React Desktop</h1>
        <p>
          React 19 + Vite + TypeScript talking to a Blood 0.0.26 backend over IPC. Window label:{" "}
          <code>{mainWindow.label}</code>.
        </p>
      </header>
      <main id="main" className="app-main" tabIndex={-1}>
        <div className="actions" role="group" aria-label="Backend commands" aria-busy={pending}>
          <button type="button" disabled={pending} onClick={() => void run("ping")}>
            {pending && activeCommand === "ping" ? "Pinging..." : "Ping backend"}
          </button>
          <button type="button" disabled={pending} onClick={() => void run("app_info")}>
            {pending && activeCommand === "app_info" ? "Loading..." : "Load app info"}
          </button>
        </div>
        <p className="status" role="status" aria-live="polite" aria-atomic="true">
          {statusText(state)}
        </p>
        <section aria-labelledby="reply-heading">
          <h2 id="reply-heading">Latest reply</h2>
          <pre className="reply" data-source={replySource(state)}>
            {replyText(state)}
          </pre>
        </section>
      </main>
      <footer className="app-footer">
        <p>
          Runs natively inside <code>bloody-web</code>; falls back to browser preview when{" "}
          <code>__BLOODY_POST__</code> is unavailable.
        </p>
      </footer>
    </>
  );
}
