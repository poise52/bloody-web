import { useState, type FormEvent } from "react";
import { pingBackend, type PingReply } from "./bloody";

type PingState =
  | { readonly phase: "idle" }
  | { readonly phase: "pending" }
  | { readonly phase: "success"; readonly reply: PingReply }
  | { readonly phase: "error"; readonly message: string };

function statusText(state: PingState): string {
  switch (state.phase) {
    case "idle":
      return "Ready.";
    case "pending":
      return "Pinging backend…";
    case "success":
      return state.reply.source === "native"
        ? "Reply received from the Blood backend."
        : "Preview reply generated in the browser.";
    case "error":
      return "Ping failed.";
  }
}

function replyText(state: PingState): string {
  switch (state.phase) {
    case "idle":
      return "No reply yet.";
    case "pending":
      return "Waiting for the ping command…";
    case "success":
      return state.reply.summary;
    case "error":
      return state.message;
  }
}

function replySource(state: PingState): string {
  switch (state.phase) {
    case "idle":
      return "idle";
    case "pending":
      return "pending";
    case "success":
      return state.reply.source;
    case "error":
      return "error";
  }
}

export default function App() {
  const [message, setMessage] = useState("hello");
  const [state, setState] = useState<PingState>({ phase: "idle" });
  const pending = state.phase === "pending";

  async function handleSubmit(event: FormEvent<HTMLFormElement>): Promise<void> {
    event.preventDefault();
    if (pending) {
      return;
    }

    const trimmed = message.trim();
    setState({ phase: "pending" });
    try {
      const reply = await pingBackend(trimmed);
      setState({ phase: "success", reply });
    } catch (error) {
      const detail = error instanceof Error ? error.message : "Unknown IPC error.";
      setState({ phase: "error", message: detail });
    }
  }

  return (
    <>
      <a className="skip-link" href="#main">
        Skip to content
      </a>
      <header className="app-header">
        <h1>bloody-web starter</h1>
        <p>React + TypeScript + Vite talking to a Blood backend over IPC.</p>
      </header>
      <main id="main" className="app-main" tabIndex={-1}>
        <form className="ping-form" onSubmit={handleSubmit} aria-busy={pending}>
          <div className="field">
            <label htmlFor="ping-message">Message</label>
            <input
              id="ping-message"
              name="message"
              type="text"
              value={message}
              maxLength={200}
              autoComplete="off"
              aria-describedby="ping-hint"
              onChange={(event) => setMessage(event.target.value)}
            />
            <p id="ping-hint" className="hint">
              Sent as the <code>message</code> argument of the <code>ping</code> command.
            </p>
          </div>
          <button type="submit" disabled={pending}>
            {pending ? "Pinging…" : "Ping backend"}
          </button>
        </form>
        <p className="status" role="status" aria-live="polite" aria-atomic="true">
          {statusText(state)}
        </p>
        <section aria-labelledby="reply-heading">
          <h2 id="reply-heading">Latest reply</h2>
          <p className="reply" data-source={replySource(state)}>
            {replyText(state)}
          </p>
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
